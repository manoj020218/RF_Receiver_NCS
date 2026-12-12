#include "mqtt/MqttService.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>

#include <cstring>

#include "events/EventPayload.h"
#include "mqtt/MqttTopics.h"

namespace mqtt {

namespace {

WiFiClient gWifiClient;
PubSubClient gClient(gWifiClient);
PendingCommand gPending{};
const identity::DeviceIdentity *gDeviceIdentity = nullptr;
const char *gPid = nullptr;
uint32_t gLastReconnectMs = 0;

CommandType ParseCommand(const char *command) {
  if (std::strcmp(command, "refresh") == 0) return CommandType::kRefresh;
  if (std::strcmp(command, "restart") == 0) return CommandType::kRestart;
  if (std::strcmp(command, "start_learning") == 0) return CommandType::kStartLearning;
  if (std::strcmp(command, "attend_call") == 0) return CommandType::kAttendCall;
  if (std::strcmp(command, "ota_update") == 0) return CommandType::kOtaUpdate;
  if (std::strcmp(command, "factory_reset") == 0) return CommandType::kFactoryReset;
  return CommandType::kUnsupported;
}

void MqttCallback(char *, uint8_t *payload, unsigned int length) {
  StaticJsonDocument<768> doc;
  if (deserializeJson(doc, payload, length) != DeserializationError::Ok ||
      gDeviceIdentity == nullptr ||
      std::strcmp(doc["deviceId"] | "", gDeviceIdentity->deviceId) != 0) {
    return;
  }

  const char *command = doc["command"] | "";
  gPending.type = ParseCommand(command);
  const unsigned int copyLen = length < sizeof(gPending.payload) - 1U
                                   ? length
                                   : sizeof(gPending.payload) - 1U;
  std::memcpy(gPending.payload, payload, copyLen);
  gPending.payload[copyLen] = '\0';
  std::strncpy(gPending.correlationId, doc["commandId"] | "",
               sizeof(gPending.correlationId) - 1);
  std::strncpy(gPending.requestedVersion, doc["targetVersion"] | "",
               sizeof(gPending.requestedVersion) - 1);
  gPending.requiresAck = true;
}

bool PublishDocument(const char *topic, JsonDocument &doc, bool retained) {
  String payload;
  payload.reserve(measureJson(doc) + 1U);
  serializeJson(doc, payload);
  return gClient.publish(topic, payload.c_str(), retained);
}

}  // namespace

bool MqttService::Begin(const identity::DeviceIdentity &deviceIdentity,
                        const char *pid) {
  gDeviceIdentity = &deviceIdentity;
  gPid = pid;
  gClient.setBufferSize(8192);
  gClient.setCallback(MqttCallback);
  return true;
}

void MqttService::Tick(uint32_t nowMs, const config::ReceiverSettings &settings,
                       bool wifiConnected) {
  if (!settings.mqttEnabled || settings.mqttHost[0] == '\0' || !wifiConnected) {
    if (gClient.connected()) gClient.disconnect();
    return;
  }

  if (!gClient.connected() && nowMs - gLastReconnectMs >= 10000) {
    gLastReconnectMs = nowMs;
    gClient.setServer(settings.mqttHost, settings.mqttPort);
    char clientId[48]{};
    std::snprintf(clientId, sizeof(clientId), "jnx-rfnc-%s",
                  gDeviceIdentity->deviceId);
    const bool ok = settings.mqttUsername[0] != '\0'
                        ? gClient.connect(clientId, settings.mqttUsername,
                                          settings.mqttPassword)
                        : gClient.connect(clientId);
    if (ok) {
      char commandTopic[160]{};
      char otaTopic[160]{};
      BuildTopic(commandTopic, sizeof(commandTopic), settings, *gDeviceIdentity, gPid,
                 "command");
      BuildTopic(otaTopic, sizeof(otaTopic), settings, *gDeviceIdentity, gPid, "ota");
      gClient.subscribe(commandTopic);
      gClient.subscribe(otaTopic);
    }
  }

  if (gClient.connected()) gClient.loop();
}

bool MqttService::IsConnected() const { return gClient.connected(); }

bool MqttService::PopCommand(PendingCommand &command) {
  if (gPending.type == CommandType::kNone) return false;
  command = gPending;
  gPending = {};
  return true;
}

bool MqttService::PublishState(const config::ReceiverSettings &settings,
                               size_t pairedRemotes, size_t activeCalls,
                               bool apMode) {
  if (!gClient.connected()) return false;
  StaticJsonDocument<256> doc;
  doc["deviceId"] = gDeviceIdentity->deviceId;
  doc["online"] = true;
  doc["pairedRemotes"] = static_cast<uint32_t>(pairedRemotes);
  doc["activeCalls"] = static_cast<uint32_t>(activeCalls);
  doc["mode"] = apMode ? "ap" : "sta";
  char topic[160]{};
  BuildTopic(topic, sizeof(topic), settings, *gDeviceIdentity, gPid, "state");
  return PublishDocument(topic, doc, true);
}

bool MqttService::PublishJsonTopic(const config::ReceiverSettings &settings,
                                   const char *suffix, JsonDocument &document,
                                   bool retained) {
  if (!gClient.connected() || suffix == nullptr || suffix[0] == '\0') {
    return false;
  }
  char topic[160]{};
  BuildTopic(topic, sizeof(topic), settings, *gDeviceIdentity, gPid, suffix);
  return PublishDocument(topic, document, retained);
}

bool MqttService::PublishSystemEvent(const config::ReceiverSettings &settings,
                                     const events::SystemEvent &event) {
  if (!gClient.connected()) return false;
  StaticJsonDocument<512> doc;
  doc["deviceId"] = gDeviceIdentity->deviceId;
  doc["eventType"] = events::EventTypeName(event.type);
  doc["uptimeMs"] = event.uptimeMs;
  JsonObject payload = doc.createNestedObject("payload");
  events::WriteEventPayload(payload, event);
  char topic[160]{};
  BuildTopic(topic, sizeof(topic), settings, *gDeviceIdentity, gPid, "event");
  return PublishDocument(topic, doc, false);
}

bool MqttService::PublishEvent(const config::ReceiverSettings &settings,
                               const char *eventType, const char *message,
                               const char *callId) {
  if (!gClient.connected()) return false;
  StaticJsonDocument<384> doc;
  doc["deviceId"] = gDeviceIdentity->deviceId;
  doc["eventType"] = eventType;
  doc["message"] = message;
  doc["callId"] = callId == nullptr ? "" : callId;
  doc["uptimeMs"] = millis();
  char topic[160]{};
  BuildTopic(topic, sizeof(topic), settings, *gDeviceIdentity, gPid, "event");
  return PublishDocument(topic, doc, false);
}

bool MqttService::PublishCommandAck(const config::ReceiverSettings &settings,
                                    const char *correlationId, bool success,
                                    const char *errorMessage) {
  if (!gClient.connected() || correlationId == nullptr || correlationId[0] == '\0')
    return false;
  StaticJsonDocument<256> doc;
  doc["commandId"] = correlationId;
  doc["deviceId"] = gDeviceIdentity->deviceId;
  doc["accepted"] = success;
  doc["status"] = success ? "completed" : "failed";
  if (!success) doc["message"] = errorMessage == nullptr ? "" : errorMessage;
  char topic[160]{};
  BuildTopic(topic, sizeof(topic), settings, *gDeviceIdentity, gPid, "command/ack");
  return PublishDocument(topic, doc, false);
}

bool MqttService::PublishOtaAck(const config::ReceiverSettings &settings,
                                const char *correlationId, bool success,
                                const char *appliedVersion,
                                const char *errorMessage) {
  if (!gClient.connected() || correlationId == nullptr || correlationId[0] == '\0')
    return false;
  StaticJsonDocument<256> doc;
  doc["requestId"] = correlationId;
  doc["deviceId"] = gDeviceIdentity->deviceId;
  doc["status"] = success ? "completed" : "failed";
  if (success && appliedVersion != nullptr) doc["appliedVersion"] = appliedVersion;
  if (!success && errorMessage != nullptr) doc["message"] = errorMessage;
  char topic[160]{};
  BuildTopic(topic, sizeof(topic), settings, *gDeviceIdentity, gPid, "ota/ack");
  return PublishDocument(topic, doc, false);
}

}  // namespace mqtt
