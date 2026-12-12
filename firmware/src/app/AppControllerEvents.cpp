#include "app/AppController.h"

#include <inttypes.h>

#include "config/TestBuildConfig.h"
#include "esp_log.h"

namespace app {

namespace {

constexpr char kTag[] = "AppEvents";
// Silence that ends a press. To be confirmed on the bench per remote model.
constexpr uint32_t kEv1527PressGapMs = 700;
constexpr uint32_t kProfilePressGapMs = 2000;

const char *ReceiverEventTypeName(rf::ReceiverEventType type) {
  switch (type) {
    case rf::ReceiverEventType::kCandidateStarted:
      return "candidate_started";
    case rf::ReceiverEventType::kCandidateUpdated:
      return "candidate_updated";
    case rf::ReceiverEventType::kAccepted:
      return "accepted";
    case rf::ReceiverEventType::kRepeatedPress:
      return "repeated_press";
    case rf::ReceiverEventType::kConflict:
      return "conflict";
    case rf::ReceiverEventType::kDecodeFailed:
      return "decode_failed";
    default:
      return "none";
  }
}

const char *DecodeStatusName(rf::RfDecodeStatus status) {
  switch (status) {
    case rf::RfDecodeStatus::kOk:
      return "ok";
    case rf::RfDecodeStatus::kEmptyFrame:
      return "empty_frame";
    case rf::RfDecodeStatus::kInvalidSync:
      return "invalid_sync";
    case rf::RfDecodeStatus::kInvalidBitCount:
      return "invalid_bit_count";
    case rf::RfDecodeStatus::kInvalidTiming:
      return "invalid_timing";
    case rf::RfDecodeStatus::kOverflow:
      return "overflow";
    default:
      return "unknown";
  }
}

const char *RemoteEventTypeName(remotes::RemoteEventType type) {
  switch (type) {
    case remotes::RemoteEventType::kMappedRemote:
      return "mapped_remote";
    case remotes::RemoteEventType::kUnknownRemote:
      return "unknown_remote";
    case remotes::RemoteEventType::kLearningCandidate:
      return "learning_candidate";
    case remotes::RemoteEventType::kLearningDuplicate:
      return "learning_duplicate";
    case remotes::RemoteEventType::kLearningConflict:
      return "learning_conflict";
    case remotes::RemoteEventType::kLearningTimeout:
      return "learning_timeout";
    case remotes::RemoteEventType::kLearningSaved:
      return "learning_saved";
    case remotes::RemoteEventType::kLearningCapacityFull:
      return "learning_capacity_full";
    default:
      return "none";
  }
}

void LogRawRfEvent(const rf::ReceiverEvent &event,
                   const remotes::RemoteEvent *remoteEvent = nullptr) {
  if (!config::kEnableVerboseRfSerialLogging) {
    return;
  }

  String pulses;
  pulses.reserve(event.capture.pulseCount * 6U + 16U);
  for (size_t index = 0; index < event.capture.pulseCount; ++index) {
    if (index > 0) {
      pulses += ',';
    }
    pulses += String(event.capture.pulses[index]);
  }

  Serial.printf(
      "[RF-RAW] event=%s decode=%s pulseCount=%u startedHigh=%u shortestUs=%u "
      "baseUs=%u bits=%u match=%u raw=0x%06" PRIX32 " remoteId=0x%05" PRIX32
      " button=%u repeat=%u\n",
      ReceiverEventTypeName(event.type), DecodeStatusName(event.decodeStatus),
      static_cast<unsigned>(event.capture.pulseCount),
      event.capture.startedHigh ? 1U : 0U, event.shortestPulseUs,
      event.frame.pulseLengthUs, event.frame.bitLength, event.matchCount,
      event.frame.rawCode, event.frame.remoteId, event.frame.buttonCode,
      event.frame.repeatCount);
  if (remoteEvent != nullptr) {
    Serial.printf("[RF-RAW] remote=%s slot=%u name=%s bed=%s\n",
                  RemoteEventTypeName(remoteEvent->type), remoteEvent->remote.slot,
                  remoteEvent->remote.name, remoteEvent->remote.bedId);
  }
  Serial.printf("[RF-RAW] pulses=%s\n", pulses.c_str());
}

}  // namespace

void AppController::HandleReceiverEvent(const rf::ReceiverEvent &event,
                                        uint32_t nowMs) {
  if (event.type == rf::ReceiverEventType::kNone) {
    return;
  }

  PulseStatusLed(nowMs);
  const auto remoteEvent = remoteService_.ProcessReceiverEvent(event, nowMs);
  const remotes::RemoteEvent *remoteEventPtr =
      remoteEvent.type == remotes::RemoteEventType::kNone ? nullptr : &remoteEvent;
  if (event.type == rf::ReceiverEventType::kAccepted ||
      remoteEvent.type == remotes::RemoteEventType::kMappedRemote) {
    PulseExternalSignalLed(nowMs);
  }
  webServer_.RecordRfObservation(event, remoteEventPtr, nowMs);
  LogRawRfEvent(event, remoteEventPtr);

  // A held button keeps sending: its repeats extend the press (hold-to-attend).
  if (event.type == rf::ReceiverEventType::kRepeatedPress) {
    const remotes::RemoteRecord *held =
        remoteService_.repository().FindByFrame(event.frame);
    if (held != nullptr && held->enabled) {
      HandleMappedPress(*held, kEv1527PressGapMs, nowMs);
    }
    return;
  }

  if (remoteEvent.type == remotes::RemoteEventType::kNone) {
    return;
  }

  if (remoteEvent.type == remotes::RemoteEventType::kMappedRemote) {
    // EV1527 frames come every ~50 ms while held; raw-profile matches only every
    // debounce period, so their press ends after a longer silence.
    const uint32_t gapMs = event.type == rf::ReceiverEventType::kAccepted
                               ? kEv1527PressGapMs
                               : kProfilePressGapMs;
    HandleMappedPress(remoteEvent.remote, gapMs, nowMs);
    return;
  }

  if (remoteEvent.type == remotes::RemoteEventType::kUnknownRemote) {
    ESP_LOGW(kTag, "Unmapped RF code=0x%06" PRIX32, event.frame.rawCode);
  } else if (remoteEvent.type == remotes::RemoteEventType::kLearningCandidate) {
    ESP_LOGI(kTag, "Learning candidate code=0x%06" PRIX32,
             remoteEvent.frame.rawCode);
  } else if (remoteEvent.type == remotes::RemoteEventType::kLearningConflict) {
    ESP_LOGW(kTag, "Learning aborted due to conflicting RF frames");
  }
}

}  // namespace app
