#include "rf/RfReceiver.h"

#include <Arduino.h>
#include <driver/gpio.h>

#include "config/Defaults.h"

namespace rf {

RfReceiver::RfReceiver()
    : decoder_({config::kRfMinimumBits, config::kRfMaximumBits,
                config::kRfDecodeTolerancePercent,
                config::kRfLongPulseFactor,
                config::kRfAlternateLongPulseFactor,
                config::kRfMaxTrimPulses}),
      validator_({config::kRfMinimumMatches, config::kRfValidationWindowMs,
                  config::kRfPressDebounceMs}) {
}

namespace {

uint16_t FindShortestPulse(const RfCaptureFrame &frame) {
  uint16_t shortest = 0;
  for (size_t index = 0; index < frame.pulseCount; ++index) {
    const uint16_t pulse = frame.pulses[index];
    if (pulse == 0) {
      continue;
    }

    shortest = shortest == 0 || pulse < shortest ? pulse : shortest;
  }
  return shortest;
}

}  // namespace

bool RfReceiver::Begin(const board::PinConfig &pins) {
  if (interruptAttached_ && pins_.rfDataGpio != board::kUnusedGpio) {
    detachInterrupt(static_cast<uint8_t>(pins_.rfDataGpio));
    interruptAttached_ = false;
  }

  pins_ = pins;
  if (!driver_.Begin(pins)) {
    return false;
  }

  ResetCapture();
  ClearEdgeSamples();
  isrLastLevel_ = driver_.ReadLevel();
  isrLastTransitionUs_ = micros();
  isrOverflowPending_ = false;
  attachInterruptArg(static_cast<uint8_t>(pins_.rfDataGpio),
                     &RfReceiver::OnEdgeInterrupt, this, CHANGE);
  interruptAttached_ = true;
  started_ = true;
  return true;
}

ReceiverEvent RfReceiver::Poll() {
  if (!started_) {
    return {};
  }

  if (isrOverflowPending_) {
    return OverflowEvent();
  }

  EdgeSample sample{};
  while (PopEdgeSample(sample)) {
    if (sample.durationUs >= config::kRfFrameGapUs) {
      if (capture_.pulseCount == 0) {
        continue;
      }
      return FinalizeFrame(millis());
    }

    if (capture_.pulseCount == 0) {
      capture_.startedHigh = sample.levelBeforeEdge;
    }

    if (capture_.pulseCount >= kMaxCapturedPulses) {
      return OverflowEvent();
    }

    capture_.pulses[capture_.pulseCount++] = sample.durationUs;
  }

  const uint32_t nowUs = micros();
  const uint32_t elapsedUs = nowUs - isrLastTransitionUs_;
  if (capture_.pulseCount > 0 && elapsedUs >= config::kRfFrameGapUs) {
    return FinalizeFrame(millis());
  }

  return {};
}

const ReceiverDiagnostics &RfReceiver::diagnostics() const {
  return diagnostics_;
}

ReceiverEvent RfReceiver::FinalizeFrame(uint32_t nowMs) {
  if (capture_.pulseCount == 0) {
    return {};
  }

  if (capture_.pulseCount < config::kRfMinimumCapturePulses) {
    ResetCapture();
    return {};
  }

  ReceiverEvent event{};
  event.capture = capture_;
  event.shortestPulseUs = FindShortestPulse(capture_);

  ++diagnostics_.capturedFrames;
  const DecodeResult decoded = decoder_.Decode(capture_);
  capture_.Clear();

  event.decodeStatus = decoded.status;
  if (decoded.status != RfDecodeStatus::kOk) {
    ++diagnostics_.decodeFailures;
    event.type = ReceiverEventType::kDecodeFailed;
    return event;
  }

  const ValidationResult validation = validator_.PushFrame(decoded.frame, nowMs);
  event.frame = validation.frame;
  event.matchCount = validation.matches;

  switch (validation.status) {
    case ValidationStatus::kCandidateStarted:
      event.type = ReceiverEventType::kCandidateStarted;
      break;
    case ValidationStatus::kCandidateUpdated:
      event.type = ReceiverEventType::kCandidateUpdated;
      break;
    case ValidationStatus::kAccepted:
      ++diagnostics_.acceptedFrames;
      event.type = ReceiverEventType::kAccepted;
      break;
    case ValidationStatus::kRepeatedPress:
      ++diagnostics_.repeatedFrames;
      event.type = ReceiverEventType::kRepeatedPress;
      break;
    case ValidationStatus::kConflictingFrame:
      ++diagnostics_.conflictingFrames;
      event.type = ReceiverEventType::kConflict;
      break;
    default:
      break;
  }

  return event;
}

ReceiverEvent RfReceiver::OverflowEvent() {
  isrOverflowPending_ = false;
  ClearEdgeSamples();
  ResetCapture();
  ++diagnostics_.overflowFrames;
  ++diagnostics_.decodeFailures;

  ReceiverEvent event{};
  event.type = ReceiverEventType::kDecodeFailed;
  event.decodeStatus = RfDecodeStatus::kOverflow;
  return event;
}

void ARDUINO_ISR_ATTR RfReceiver::OnEdgeInterrupt(void *arg) {
  static_cast<RfReceiver *>(arg)->HandleEdgeInterrupt();
}

void ARDUINO_ISR_ATTR RfReceiver::HandleEdgeInterrupt() {
  const uint32_t nowUs = micros();
  const bool currentLevel =
      gpio_get_level(static_cast<gpio_num_t>(pins_.rfDataGpio)) == HIGH;
  const uint32_t elapsedUs = nowUs - isrLastTransitionUs_;
  const bool levelBeforeEdge = isrLastLevel_;
  isrLastTransitionUs_ = nowUs;
  isrLastLevel_ = currentLevel;

  const size_t nextHead = (edgeHead_ + 1U) % kEdgeBufferCapacity;
  if (nextHead == edgeTail_) {
    isrOverflowPending_ = true;
    return;
  }

  edgeSamples_[edgeHead_].durationUs =
      static_cast<uint16_t>(elapsedUs > UINT16_MAX ? UINT16_MAX : elapsedUs);
  edgeSamples_[edgeHead_].levelBeforeEdge = levelBeforeEdge;
  edgeHead_ = nextHead;
}

bool RfReceiver::PopEdgeSample(EdgeSample &sample) {
  noInterrupts();
  const size_t tail = edgeTail_;
  if (tail == edgeHead_) {
    interrupts();
    return false;
  }

  sample.durationUs = edgeSamples_[tail].durationUs;
  sample.levelBeforeEdge = edgeSamples_[tail].levelBeforeEdge;
  edgeTail_ = (tail + 1U) % kEdgeBufferCapacity;
  interrupts();
  return true;
}

void RfReceiver::ClearEdgeSamples() {
  noInterrupts();
  edgeTail_ = edgeHead_;
  interrupts();
}

void RfReceiver::ResetCapture() {
  capture_.Clear();
}

}  // namespace rf
