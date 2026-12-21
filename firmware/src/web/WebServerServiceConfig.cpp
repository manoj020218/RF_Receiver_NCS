#include "web/WebServerService.h"

#include <Arduino.h>

#include <cstring>

#include "web/WebServerShared.h"

namespace web {

bool WebServerService::ApplyConfigPatch(JsonVariantConst request,
                                        bool preserveSecrets) {
  auto settings = configManager_.settings();
  const char *wifiSsid = request["wifiSsid"] | "";
  if (wifiSsid[0] == '\0') {
    wifiSsid = request["ssid"] | settings.wifiSsid;
  }
  strlcpy(settings.deviceDisplayName,
          request["deviceDisplayName"] | settings.deviceDisplayName,
          sizeof(settings.deviceDisplayName));
  strlcpy(settings.tenantId, request["tenantId"] | settings.tenantId,
          sizeof(settings.tenantId));
  strlcpy(settings.siteId, request["siteId"] | settings.siteId,
          sizeof(settings.siteId));
  strlcpy(settings.wardId, request["wardId"] | settings.wardId,
          sizeof(settings.wardId));
  strlcpy(settings.roomId, request["roomId"] | settings.roomId,
          sizeof(settings.roomId));
  strlcpy(settings.wifiSsid, wifiSsid, sizeof(settings.wifiSsid));
  if (request.containsKey("wifiPassword") || request.containsKey("password")) {
    const char *password = request["wifiPassword"] | "";
    if (password[0] == '\0') {
      password = request["password"] | "";
    }
    if (!preserveSecrets || password[0] != '\0') {
      strlcpy(settings.wifiPassword, password, sizeof(settings.wifiPassword));
    }
  }
  settings.mqttEnabled = request["mqttEnabled"] | settings.mqttEnabled;
  strlcpy(settings.mqttHost, request["mqttHost"] | settings.mqttHost,
          sizeof(settings.mqttHost));
  settings.mqttPort = request["mqttPort"] | settings.mqttPort;
  strlcpy(settings.mqttUsername,
          request["mqttUsername"] | settings.mqttUsername,
          sizeof(settings.mqttUsername));
  if (request.containsKey("mqttPassword")) {
    const char *password = request["mqttPassword"] | "";
    if (!preserveSecrets || password[0] != '\0') {
      strlcpy(settings.mqttPassword, password, sizeof(settings.mqttPassword));
    }
  }
  settings.espNowEnabled = request["espNowEnabled"] | settings.espNowEnabled;
  settings.espNowBroadcast =
      request["espNowBroadcast"] | settings.espNowBroadcast;
  settings.espNowChannel = request["espNowChannel"] | settings.espNowChannel;
  strlcpy(settings.espNowPeerMac,
          request["espNowPeerMac"] | settings.espNowPeerMac,
          sizeof(settings.espNowPeerMac));
  strlcpy(settings.otaUrl, request["otaUrl"] | settings.otaUrl,
          sizeof(settings.otaUrl));
  strlcpy(settings.otaChannel, request["otaChannel"] | settings.otaChannel,
          sizeof(settings.otaChannel));
  settings.bleProvisioningEnabled =
      request["bleProvisioningEnabled"] | settings.bleProvisioningEnabled;
  if (!configManager_.Save(settings)) return false;
  wifiManager_.ApplySettings(settings);
  espNowService_.ApplySettings(settings);
  return true;
}

void WebServerService::FillConfigDocument(JsonDocument &document) const {
  const auto &settings = configManager_.settings();
  document["deviceDisplayName"] = settings.deviceDisplayName;
  document["tenantId"] = settings.tenantId;
  document["siteId"] = settings.siteId;
  document["wardId"] = settings.wardId;
  document["roomId"] = settings.roomId;
  document["wifiSsid"] = settings.wifiSsid;
  document["wifiPasswordSet"] = settings.wifiPassword[0] != '\0';
  document["mqttEnabled"] = settings.mqttEnabled;
  document["mqttHost"] = settings.mqttHost;
  document["mqttPort"] = settings.mqttPort;
  document["mqttUsername"] = settings.mqttUsername;
  document["mqttPasswordSet"] = settings.mqttPassword[0] != '\0';
  document["espNowEnabled"] = settings.espNowEnabled;
  document["espNowBroadcast"] = settings.espNowBroadcast;
  document["espNowChannel"] = settings.espNowChannel;
  document["espNowPeerMac"] = settings.espNowPeerMac;
  document["otaUrl"] = settings.otaUrl;
  document["otaChannel"] = settings.otaChannel;
  document["bleProvisioningEnabled"] = settings.bleProvisioningEnabled;
}

void WebServerService::HandleLearnStart() {
  const auto event = remoteService_.StartLearning(millis(), 20000);
  const bool ok = event.type != remotes::RemoteEventType::kLearningCapacityFull;
  Server().send(ok ? 200 : 409, "application/json",
                ok ? "{\"status\":\"learning_started\"}"
                   : "{\"status\":\"capacity_full\"}");
}

void WebServerService::HandleLearnFreeze() {
  const bool ok = remoteService_.FreezeLearningCandidate();
  Server().send(ok ? 200 : 409, "application/json",
                ok ? "{\"status\":\"learning_frozen\"}"
                   : "{\"status\":\"no_learning_candidate\"}");
}

void WebServerService::HandleRemoteSave() {
  StaticJsonDocument<256> request;
  if (deserializeJson(request, Server().arg("plain")) != DeserializationError::Ok) {
    Server().send(400, "application/json", "{\"status\":\"invalid_json\"}");
    return;
  }

  remotes::RemoteMetadata metadata{};
  const auto &settings = configManager_.settings();
  strlcpy(metadata.name, request["name"] | "", sizeof(metadata.name));
  if (metadata.name[0] == '\0') {
    std::snprintf(metadata.name, sizeof(metadata.name), "remote-%u",
                  remoteService_.repository().Count() + 1U);
  }
  strlcpy(metadata.siteId, request["siteId"] | settings.siteId, sizeof(metadata.siteId));
  strlcpy(metadata.wardId, request["wardId"] | settings.wardId, sizeof(metadata.wardId));
  strlcpy(metadata.roomId, request["roomId"] | settings.roomId, sizeof(metadata.roomId));
  strlcpy(metadata.bedId, request["bedId"] | "", sizeof(metadata.bedId));
  metadata.type = static_cast<remotes::RemoteButtonType>(
      request["type"] | static_cast<uint8_t>(remotes::RemoteButtonType::kUnknown));
  const auto result = remoteService_.CompleteLearning(metadata, millis());
  if (result.type == remotes::RemoteEventType::kLearningSaved) {
    events::SystemEvent event{};
    event.type = events::SystemEventType::kRemoteAdded;
    event.uptimeMs = millis();
    event.remoteSlot = result.remote.slot;
    std::snprintf(event.remoteName, sizeof(event.remoteName), "%s",
                  result.remote.name);
    std::snprintf(event.bedId, sizeof(event.bedId), "%s", result.remote.bedId);
    std::snprintf(event.message, sizeof(event.message), "%s",
                  "Remote learned and saved");
    PublishSystemEvent(event);
  }
  switch (result.type) {
    case remotes::RemoteEventType::kLearningSaved:
      Server().send(200, "application/json", "{\"status\":\"remote_saved\"}");
      return;
    case remotes::RemoteEventType::kLearningDuplicate:
      Server().send(409, "application/json",
                    "{\"status\":\"learning_duplicate\"}");
      return;
    case remotes::RemoteEventType::kLearningCapacityFull:
      Server().send(409, "application/json",
                    "{\"status\":\"capacity_full\"}");
      return;
    case remotes::RemoteEventType::kNone:
      Server().send(409, "application/json",
                    "{\"status\":\"no_learning_candidate\"}");
      return;
    default:
      Server().send(409, "application/json",
                    "{\"status\":\"learning_failed\"}");
      return;
  }
}

void WebServerService::HandleCallAttend() {
  // {"callId": "...", "attendedBy": "Sister Mary", "via": "app" | "web"}
  StaticJsonDocument<256> request;
  if (deserializeJson(request, Server().arg("plain")) != DeserializationError::Ok) {
    Server().send(400, "application/json", "{\"status\":\"invalid_json\"}");
    return;
  }
  const char *via = request["via"] | "web";
  const calls::AttendMethod method = std::strcmp(via, "app") == 0
                                         ? calls::AttendMethod::kApp
                                         : calls::AttendMethod::kWeb;
  const bool ok = attend_ && attend_(request["callId"] | "", method,
                                     request["attendedBy"] | "");
  Server().send(ok ? 200 : 404, "application/json",
                ok ? "{\"status\":\"attended\"}" : "{\"status\":\"not_found\"}");
}

/* {"slot": 3, "name": "Bed 12", "bedId": "12", "wardId": "ICU", "roomId": "", "type": 2} */
void WebServerService::HandleRemoteUpdate() {
  StaticJsonDocument<384> request;
  if (deserializeJson(request, Server().arg("plain")) != DeserializationError::Ok) {
    Server().send(400, "application/json", "{\"status\":\"invalid_json\"}");
    return;
  }
  const uint8_t slot = request["slot"] | 0;
  const remotes::RemoteRecord *existing = remoteService_.repository().FindBySlot(slot);
  if (existing == nullptr) {
    Server().send(404, "application/json", "{\"status\":\"not_found\"}");
    return;
  }
  remotes::RemoteMetadata metadata{};
  strlcpy(metadata.name, request["name"] | existing->name, sizeof(metadata.name));
  strlcpy(metadata.wardId, request["wardId"] | existing->wardId, sizeof(metadata.wardId));
  strlcpy(metadata.roomId, request["roomId"] | existing->roomId, sizeof(metadata.roomId));
  strlcpy(metadata.bedId, request["bedId"] | existing->bedId, sizeof(metadata.bedId));
  metadata.type = static_cast<remotes::RemoteButtonType>(
      request["type"] | static_cast<uint8_t>(existing->type));
  const bool ok = remoteService_.UpdateRemote(slot, metadata, millis());
  Server().send(ok ? 200 : 500, "application/json",
                ok ? "{\"status\":\"remote_updated\"}" : "{\"status\":\"save_failed\"}");
}

/* {"slot": 3} */
void WebServerService::HandleRemoteDelete() {
  StaticJsonDocument<64> request;
  if (deserializeJson(request, Server().arg("plain")) != DeserializationError::Ok) {
    Server().send(400, "application/json", "{\"status\":\"invalid_json\"}");
    return;
  }
  const uint8_t slot = request["slot"] | 0;
  const remotes::RemoteRecord *existing = remoteService_.repository().FindBySlot(slot);
  if (existing == nullptr) {
    Server().send(404, "application/json", "{\"status\":\"not_found\"}");
    return;
  }
  events::SystemEvent event{};
  event.type = events::SystemEventType::kRemoteDeleted;
  event.uptimeMs = millis();
  event.remoteSlot = slot;
  std::snprintf(event.remoteName, sizeof(event.remoteName), "%s", existing->name);
  std::snprintf(event.bedId, sizeof(event.bedId), "%s", existing->bedId);
  const bool ok = remoteService_.RemoveRemote(slot);
  if (ok) PublishSystemEvent(event);
  Server().send(ok ? 200 : 500, "application/json",
                ok ? "{\"status\":\"remote_deleted\"}" : "{\"status\":\"save_failed\"}");
}

void WebServerService::HandleNetworkUpdate() {
  DynamicJsonDocument request(2048);
  const DeserializationError error =
      deserializeJson(request, Server().arg("plain"));
  if (error != DeserializationError::Ok) {
    Server().send(
        400, "application/json",
        error == DeserializationError::NoMemory
            ? "{\"status\":\"payload_too_large\"}"
            : "{\"status\":\"invalid_json\"}");
    return;
  }
  const bool ok = ApplyConfigPatch(request.as<JsonVariantConst>(), true);
  Server().send(ok ? 200 : 500, "application/json",
                ok ? "{\"status\":\"config_saved\"}"
                   : "{\"status\":\"save_failed\"}");
}

// Cloud alerts (home care): broker login only. Unlike PUT /config this does not
// touch Wi-Fi, so the phone stays connected while it links the receiver.
void WebServerService::HandleCloudGet() {
  const auto &settings = configManager_.settings();
  StaticJsonDocument<384> document;
  document["enabled"] = settings.mqttEnabled != 0;
  document["host"] = settings.mqttHost;
  document["port"] = settings.mqttPort;
  document["username"] = settings.mqttUsername;
  document["passwordSet"] = settings.mqttPassword[0] != '\0';
  document["connected"] = mqttService_.IsConnected();
  document["clockSet"] = time(nullptr) > 1700000000;
  String body;
  serializeJson(document, body);
  Server().send(200, "application/json", body);
}

void WebServerService::HandleCloudPut() {
  StaticJsonDocument<512> request;
  if (deserializeJson(request, Server().arg("plain")) != DeserializationError::Ok) {
    Server().send(400, "application/json", "{\"status\":\"invalid_json\"}");
    return;
  }
  auto settings = configManager_.settings();
  settings.mqttEnabled = (request["enabled"] | (settings.mqttEnabled != 0)) ? 1 : 0;
  strlcpy(settings.mqttHost, request["host"] | settings.mqttHost, sizeof(settings.mqttHost));
  settings.mqttPort = request["port"] | settings.mqttPort;
  strlcpy(settings.mqttUsername, request["username"] | settings.mqttUsername,
          sizeof(settings.mqttUsername));
  if (request.containsKey("password")) {
    strlcpy(settings.mqttPassword, request["password"] | "", sizeof(settings.mqttPassword));
  }
  const bool ok = configManager_.Save(settings);
  Server().send(ok ? 200 : 500, "application/json",
                ok ? "{\"status\":\"cloud_saved\"}" : "{\"status\":\"save_failed\"}");
}

}  // namespace web
