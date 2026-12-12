#include "app/AppController.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include <cstdio>
#include <cstring>

#include "esp_log.h"

namespace app {

namespace {

constexpr char kTag[] = "AppCommands";

}  // namespace

void AppController::HandleMqttCommand(const mqtt::PendingCommand &command,
                                      uint32_t nowMs) {
  bool success = false;
  char error[96] = "Unsupported command";
  const auto &settings = configManager_.settings();

  switch (command.type) {
    case mqtt::CommandType::kRefresh:
      mqttService_.PublishState(settings, remoteService_.repository().Count(),
                                callManager_.ActiveCount(),
                                wifiManager_.IsAccessPointMode());
      success = true;
      std::snprintf(error, sizeof(error), "%s", "");
      break;
    case mqtt::CommandType::kRestart:
      success = true;
      ScheduleRestart(nowMs, 800);
      break;
    case mqtt::CommandType::kStartLearning:
      success = remoteService_.StartLearning(nowMs, 20000).type !=
                remotes::RemoteEventType::kLearningCapacityFull;
      std::snprintf(error, sizeof(error), "%s",
                    success ? "" : "Remote storage full");
      break;
    case mqtt::CommandType::kAttendCall: {
      StaticJsonDocument<256> doc;
      const bool parsed =
          deserializeJson(doc, command.payload) == DeserializationError::Ok;
      const auto result =
          parsed ? callManager_.AttendCall(doc["callId"] | "", nowMs)
                 : calls::CallEvent{};
      success = result.type == calls::CallEventType::kAttended;
      std::snprintf(error, sizeof(error), "%s",
                    parsed ? "Call not found" : "Invalid command payload");
      if (success) {
        events::SystemEvent eventPayload{};
        eventPayload.type = events::SystemEventType::kCallAttended;
        eventPayload.uptimeMs = nowMs;
        eventPayload.remoteSlot = result.call.remoteSlot;
        std::snprintf(eventPayload.callId, sizeof(eventPayload.callId), "%s",
                      result.call.callId);
        std::snprintf(eventPayload.message, sizeof(eventPayload.message), "%s",
                      "Call attended remotely");
        PublishSystemEvent(eventPayload);
      }
      break;
    }
    case mqtt::CommandType::kOtaUpdate: {
      StaticJsonDocument<384> doc;
      ota::OtaRequest request{};
      if (deserializeJson(doc, command.payload) != DeserializationError::Ok) {
        std::snprintf(error, sizeof(error), "%s", "Invalid OTA payload");
      } else {
        const char *targetVersion = doc["targetVersion"] | "";
        if (targetVersion[0] == '\0') {
          targetVersion = doc["version"] | command.requestedVersion;
        }
        strlcpy(request.url, doc["url"] | settings.otaUrl, sizeof(request.url));
        strlcpy(request.version, targetVersion, sizeof(request.version));
        strlcpy(request.checksum, doc["checksum"] | "", sizeof(request.checksum));
        success = otaManager_.RequestCloudUpdate(request, error, sizeof(error));
        if (success) {
          strlcpy(otaCorrelationId_, command.correlationId,
                  sizeof(otaCorrelationId_));
          strlcpy(otaRequestedVersion_, request.version,
                  sizeof(otaRequestedVersion_));
        } else {
          mqttService_.PublishOtaAck(settings, command.correlationId, false, nullptr,
                                     error);
        }
      }
      return;
    }
    default:
      break;
  }

  if (command.requiresAck) {
    mqttService_.PublishCommandAck(settings, command.correlationId, success,
                                   success ? nullptr : error);
  }
}

void AppController::HandleOtaState(uint32_t nowMs) {
  if (otaCorrelationId_[0] != '\0' &&
      std::strcmp(otaManager_.Phase(), "error") == 0) {
    mqttService_.PublishOtaAck(configManager_.settings(), otaCorrelationId_, false,
                               nullptr, otaManager_.Message());
    otaCorrelationId_[0] = '\0';
    otaRequestedVersion_[0] = '\0';
  }

  if (!otaManager_.ShouldReboot()) {
    return;
  }

  if (otaCorrelationId_[0] != '\0') {
    mqttService_.PublishOtaAck(configManager_.settings(), otaCorrelationId_, true,
                               otaRequestedVersion_, nullptr);
    otaCorrelationId_[0] = '\0';
    otaRequestedVersion_[0] = '\0';
  }
  ScheduleRestart(nowMs, 1200);
}

}  // namespace app
