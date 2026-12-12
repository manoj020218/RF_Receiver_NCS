#include "app/AppController.h"

#include <inttypes.h>

#include "config/TestBuildConfig.h"
#include "esp_log.h"

namespace app {

namespace {

constexpr char kTag[] = "AppEvents";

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

  if (remoteEvent.type == remotes::RemoteEventType::kNone) {
    return;
  }

  if (remoteEvent.type == remotes::RemoteEventType::kMappedRemote) {
    const auto callEvent =
        callManager_.HandleRemotePress(remoteEvent.remote, nowMs);
    if (callEvent.type == calls::CallEventType::kCreated) {
      events::SystemEvent eventPayload{};
      eventPayload.type = events::SystemEventType::kCallActivated;
      eventPayload.uptimeMs = nowMs;
      eventPayload.remoteSlot = callEvent.call.remoteSlot;
      std::snprintf(eventPayload.callId, sizeof(eventPayload.callId), "%s",
                    callEvent.call.callId);
      std::snprintf(eventPayload.remoteName, sizeof(eventPayload.remoteName), "%s",
                    remoteEvent.remote.name);
      std::snprintf(eventPayload.bedId, sizeof(eventPayload.bedId), "%s",
                    remoteEvent.remote.bedId);
      std::snprintf(eventPayload.message, sizeof(eventPayload.message), "%s",
                    "New nurse call created");
      ESP_LOGI(kTag, "Call created id=%s slot=%u", callEvent.call.callId,
               callEvent.call.remoteSlot);
      PublishSystemEvent(eventPayload);
    } else if (callEvent.type == calls::CallEventType::kRepeated) {
      events::SystemEvent eventPayload{};
      eventPayload.type = events::SystemEventType::kCallRepeated;
      eventPayload.uptimeMs = nowMs;
      eventPayload.remoteSlot = callEvent.call.remoteSlot;
      eventPayload.repeatCount = callEvent.call.pressCount;
      std::snprintf(eventPayload.callId, sizeof(eventPayload.callId), "%s",
                    callEvent.call.callId);
      std::snprintf(eventPayload.remoteName, sizeof(eventPayload.remoteName), "%s",
                    remoteEvent.remote.name);
      std::snprintf(eventPayload.bedId, sizeof(eventPayload.bedId), "%s",
                    remoteEvent.remote.bedId);
      std::snprintf(eventPayload.message, sizeof(eventPayload.message), "%s",
                    "Existing nurse call repeated");
      ESP_LOGI(kTag, "Call repeated id=%s count=%u", callEvent.call.callId,
               callEvent.call.pressCount);
      PublishSystemEvent(eventPayload);
    }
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
