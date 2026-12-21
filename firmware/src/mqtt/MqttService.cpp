#include "mqtt/MqttService.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>

#include <cstring>
#include <ctime>

#include "events/EventPayload.h"
#include "mqtt/MqttRootCa.h"
#include "mqtt/MqttTopics.h"

namespace mqtt {

namespace {

// Port 8883 = TLS, checked against the Let's Encrypt roots; any other port = plain MQTT (LAN brokers).
constexpr uint16_t kTlsPort = 8883;
// Reconnect back-off: 10 s, doubling up to 60 s, so a dead internet line is not hammered
// but an SOS alert path comes back within a minute of the line returning.
constexpr uint32_t kRetryMinMs = 10000;
constexpr uint32_t kRetryMaxMs = 60000;
// A certificate can only be checked once the clock is set (internet time or the phone).
constexpr time_t kClockValidAfter = 1700000000;  // Nov 2023

WiFiClient gPlainClient;
WiFiClientSecure gTlsClient;
PubSubClient gClient;
bool gClientChosen = false;
bool gUsingTls = false;
PendingCommand gPending{};
const identity::DeviceIdentity *gDeviceIdentity = nullptr;
const char *gPid = nullptr;
uint32_t gLastReconnectMs = 0;
uint32_t gRetryDelayMs = 0;  // 0 = try at once
uint32_t gSettingsSignature = 0;

uint32_t Fnv1a(uint32_t hash, const char *text) {
  for (; *text != '\0'; ++text) hash = (hash ^ static_cast<uint8_t>(*text)) * 16777619u;
  return (hash ^ 0xFFu) * 16777619u;  // separator, so "ab"+"c" differs from "a"+"bc"
}

uint32_t SettingsSignature(const config::ReceiverSettings &settings) {
  uint32_t hash = 2166136261u;
  hash = Fnv1a(hash, settings.mqttHost);
  hash = Fnv1a(hash, settings.mqttUsername);
  hash = Fnv1a(hash, settings.mqttPassword);
  return (hash ^ settings.mqttPort) * 16777619u;
}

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
  gClient.setCallback(MqttCallback);
  return true;
}

void MqttService::Tick(uint32_t nowMs, const config::ReceiverSettings &settings,
                       bool wifiConnected) {
  if (!settings.mqttEnabled || settings.mqttHost[0] == '\0' || !wifiConnected) {
    if (gClient.connected()) {
      if (gDeviceIdentity != nullptr && wifiConnected) {
        char statusTopic[160]{};
        BuildTopic(statusTopic, sizeof(statusTopic), settings, *gDeviceIdentity, gPid, "status");
        gClient.publish(statusTopic, "disabled", true);  // a clean disconnect sends no will
      }
      gClient.disconnect();
    }
    gRetryDelayMs = 0;
    return;
  }

  // New broker settings or login (the app links the receiver to cloud alerts): reconnect now.
  const uint32_t signature = SettingsSignature(settings);
  if (signature != gSettingsSignature) {
    gSettingsSignature = signature;
    if (gClient.connected()) gClient.disconnect();
    gRetryDelayMs = 0;
  }

  if (!gClient.connected() && nowMs - gLastReconnectMs >= gRetryDelayMs) {
    const bool tls = settings.mqttPort == kTlsPort;
    if (tls && std::time(nullptr) < kClockValidAfter) return;  // wait for the clock
    gLastReconnectMs = nowMs;
    if (!gClientChosen || tls != gUsingTls) {
      if (tls) gClient.setClient(gTlsClient);
      else gClient.setClient(gPlainClient);
      gUsingTls = tls;
      gClientChosen = true;
    }
    if (tls) {
      gTlsClient.setCACert(kMqttRootCa);
      gTlsClient.setHandshakeTimeout(12);
    }
    // Cloud broker: status and call events only (under 1 KB). Local brokers also get the
    // telemetry topics (call history up to ~8 KB).
    gClient.setBufferSize(tls ? 1536 : 8192);
    gClient.setSocketTimeout(8);
    gClient.setKeepAlive(30);  // the broker publishes "offline" about 45 s after power or line loss
    gClient.setServer(settings.mqttHost, settings.mqttPort);
    char clientId[48]{};
    std::snprintf(clientId, sizeof(clientId), "jnx-rfnc-%s",
                  gDeviceIdentity->deviceId);
    char statusTopic[160]{};
    BuildTopic(statusTopic, sizeof(statusTopic), settings, *gDeviceIdentity, gPid, "status");
    const bool hasUser = settings.mqttUsername[0] != '\0';
    const bool ok = gClient.connect(clientId, hasUser ? settings.mqttUsername : nullptr,
                                    hasUser ? settings.mqttPassword : nullptr,
                                    statusTopic, 1, true, "offline");
    gRetryDelayMs = ok ? kRetryMinMs
                       : (gRetryDelayMs < kRetryMinMs ? kRetryMinMs
                          : gRetryDelayMs * 2 > kRetryMaxMs ? kRetryMaxMs
                                                            : gRetryDelayMs * 2);
    if (ok) {
      gClient.publish(statusTopic, "online", true);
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
