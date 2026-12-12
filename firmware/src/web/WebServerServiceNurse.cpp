// Nurse-call endpoints (0.2.0):
//   GET/PUT /api/v1/nurse/settings   relay, hold-to-attend, overdue, time zone, wards
//   GET/POST /api/v1/time            clock; phones and the web page send their time
//   POST /api/v1/relay/test          one alert with the current relay settings
#include "web/WebServerService.h"

#include <Arduino.h>
#include <WiFi.h>

#include "web/WebServerShared.h"

namespace web {

void WebServerService::AttachNurse(nurse::NurseSettingsStore *settings,
                                   nurse::TimeService *time,
                                   nurse::RelayService *relay,
                                   AttendHandler attend) {
  nurseSettings_ = settings;
  time_ = time;
  relay_ = relay;
  attend_ = std::move(attend);
}

void WebServerService::AppendNurseStatus(JsonDocument &document) const {
  const uint32_t nowMs = millis();
  document["activeCalls"] = callManager_.ActiveCount();
  if (wifiManager_.IsStationConnected()) document["stationIp"] = WiFi.localIP().toString();
  if (relay_ != nullptr) {
    document["relayAvailable"] = relay_->Available();
    document["relayOn"] = relay_->IsOn();
  }
  if (time_ != nullptr) {
    JsonObject t = document.createNestedObject("time");
    t["epoch"] = time_->Epoch();
    t["source"] = time_->SourceName();
    t["lastSyncAgeS"] = time_->LastSyncAgeSec(nowMs);
    if (nurseSettings_ != nullptr) {
      t["tzOffsetMinutes"] = nurseSettings_->settings().tzOffsetMinutes;
    }
  }
}

void WebServerService::HandleNurseSettingsGet() {
  if (nurseSettings_ == nullptr) {
    Server().send(503, "application/json", "{\"status\":\"not_ready\"}");
    return;
  }
  DynamicJsonDocument document(1024);
  nurseSettings_->Fill(document.to<JsonObject>());
  SendJson(document);
}

void WebServerService::HandleNurseSettingsPut() {
  if (nurseSettings_ == nullptr) {
    Server().send(503, "application/json", "{\"status\":\"not_ready\"}");
    return;
  }
  DynamicJsonDocument request(1536);
  if (deserializeJson(request, Server().arg("plain")) != DeserializationError::Ok) {
    Server().send(400, "application/json", "{\"status\":\"invalid_json\"}");
    return;
  }
  char error[80]{};
  if (!nurseSettings_->Apply(request.as<JsonVariantConst>(), error, sizeof(error))) {
    DynamicJsonDocument reply(192);
    reply["status"] = "invalid";
    reply["error"] = error;
    String body;
    serializeJson(reply, body);
    Server().send(422, "application/json", body);
    return;
  }
  DynamicJsonDocument document(1024);
  nurseSettings_->Fill(document.to<JsonObject>());
  SendJson(document);
}

void WebServerService::HandleTimeGet() {
  DynamicJsonDocument document(256);
  AppendNurseStatus(document);
  DynamicJsonDocument out(256);
  out.set(document["time"]);
  SendJson(out);
}

/* {"epoch": 1765531200, "tzOffsetMinutes": 330}. Internet time, when the receiver has
 * it, wins over the phone's; the reply says which one is in use. */
void WebServerService::HandleTimePost() {
  StaticJsonDocument<128> request;
  if (time_ == nullptr ||
      deserializeJson(request, Server().arg("plain")) != DeserializationError::Ok) {
    Server().send(400, "application/json", "{\"status\":\"invalid_json\"}");
    return;
  }
  const uint32_t epoch = request["epoch"] | 0UL;
  const bool changed = time_->SetFromClient(epoch, millis());
  if (nurseSettings_ != nullptr && request["tzOffsetMinutes"].is<int>()) {
    const int tz = request["tzOffsetMinutes"].as<int>();
    if (tz >= -720 && tz <= 840) nurseSettings_->SetTzOffset(static_cast<int16_t>(tz));
  }
  DynamicJsonDocument document(256);
  AppendNurseStatus(document);
  DynamicJsonDocument out(320);
  out.set(document["time"]);
  out["changed"] = changed;
  SendJson(out);
}

void WebServerService::HandleRelayTest() {
  if (relay_ == nullptr || nurseSettings_ == nullptr || !relay_->Available()) {
    Server().send(503, "application/json", "{\"status\":\"no_relay\"}");
    return;
  }
  if (nurseSettings_->settings().relayMode == nurse::RelayMode::kOff) {
    Server().send(409, "application/json", "{\"status\":\"relay_off\"}");
    return;
  }
  if (nurseSettings_->settings().relayMode == nurse::RelayMode::kPulse) {
    relay_->Trigger(nurseSettings_->settings(), millis());   // exactly what a call does
  } else {
    relay_->Test(3000, millis());   // timed / until-attended: 3 s is enough to check wiring
  }
  Server().send(200, "application/json", "{\"status\":\"relay_triggered\"}");
}

}  // namespace web
