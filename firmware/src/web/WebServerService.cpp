#include "web/WebServerService.h"

#include <LittleFS.h>

#include "config/TestBuildConfig.h"
#include "web/AccessKey.h"
#include "web/WebServerShared.h"

namespace web {

namespace {

WebServer gServer(80);

}  // namespace

WebServer &Server() { return gServer; }

void SendJson(const JsonDocument &document) {
  String payload;
  serializeJson(document, payload);
  gServer.send(200, "application/json", payload);
}

// {"name":[item,item,...]} sent chunked, one item at a time: a long list never needs one
// big block of RAM (with TLS and Bluetooth running, a 12 KB block is often not free).
void BeginJsonList(const char *name) {
  gServer.setContentLength(CONTENT_LENGTH_UNKNOWN);
  gServer.send(200, "application/json", "");
  String head = "{\"";
  head += name;
  head += "\":[";
  gServer.sendContent(head);
}

void SendJsonListItem(const JsonDocument &item, bool first) {
  String text;
  if (!first) text += ',';
  serializeJson(item, text);
  gServer.sendContent(text);
}

void EndJsonList() {
  gServer.sendContent("]}");
  gServer.sendContent("");  // last chunk
}

WebServerService::WebServerService(
    const identity::DeviceIdentity &deviceIdentity,
    config::ConfigManager &configManager, connectivity::WifiManager &wifiManager,
    remotes::RemoteService &remoteService, calls::CallManager &callManager,
    mqtt::MqttService &mqttService, ota::OtaManager &otaManager,
    connectivity::BleProvisioningService &bleProvisioning,
    connectivity::EspNowService &espNowService)
    : deviceIdentity_(deviceIdentity),
      configManager_(configManager),
      wifiManager_(wifiManager),
      remoteService_(remoteService),
      callManager_(callManager),
      mqttService_(mqttService),
      otaManager_(otaManager),
      bleProvisioning_(bleProvisioning),
      espNowService_(espNowService) {}

bool WebServerService::Begin() {
  auto &server = Server();
  server.on("/", HTTP_GET, [this]() { HandleIndex(); });
  server.on("/api/v1/device", HTTP_GET, [this]() { HandleDevice(); });
  server.on("/api/v1/status", HTTP_GET, [this]() { if (Authorized()) HandleStatus(); });
  server.on("/api/v1/rf/last", HTTP_GET, [this]() { if (Authorized()) HandleLastRf(); });
  if (config::kEnableRfProfileProvisioning) {
    server.on("/api/v1/rf/profiles", HTTP_GET, [this]() { if (Authorized()) HandleRfProfiles(); });
    server.on("/api/v1/rf/profiles", HTTP_POST,
              [this]() { if (Authorized()) HandleRfProfileSave(); });
  }
  server.on("/api/v1/config", HTTP_GET, [this]() { if (Authorized()) HandleConfig(); });
  server.on("/api/v1/config", HTTP_PUT, [this]() { if (Authorized()) HandleNetworkUpdate(); });
  server.on("/api/v1/cloud", HTTP_GET, [this]() { if (Authorized()) HandleCloudGet(); });
  server.on("/api/v1/cloud", HTTP_PUT, [this]() { if (Authorized()) HandleCloudPut(); });
  server.on("/api/v1/provisioning/info", HTTP_GET,
            [this]() { if (Authorized()) HandleProvisioningInfo(); });
  server.on("/api/v1/remotes", HTTP_GET, [this]() { if (Authorized()) HandleRemotes(); });
  server.on("/api/v1/remotes", HTTP_POST, [this]() { if (Authorized()) HandleRemoteSave(); });
  server.on("/api/v1/remotes/update", HTTP_POST, [this]() { if (Authorized()) HandleRemoteUpdate(); });
  server.on("/api/v1/remotes/delete", HTTP_POST, [this]() { if (Authorized()) HandleRemoteDelete(); });
  server.on("/api/v1/remotes/learn/start", HTTP_POST,
            [this]() { if (Authorized()) HandleLearnStart(); });
  server.on("/api/v1/remotes/learn/freeze", HTTP_POST,
            [this]() { if (Authorized()) HandleLearnFreeze(); });
  server.on("/api/v1/calls/active", HTTP_GET, [this]() { if (Authorized()) HandleCalls(); });
  server.on("/api/v1/calls/history", HTTP_GET,
            [this]() { if (Authorized()) HandleCallHistory(); });
  server.on("/api/v1/calls/attend", HTTP_POST, [this]() { if (Authorized()) HandleCallAttend(); });
  server.on("/api/v1/nurse/settings", HTTP_GET, [this]() { if (Authorized()) HandleNurseSettingsGet(); });
  server.on("/api/v1/nurse/settings", HTTP_PUT, [this]() { if (Authorized()) HandleNurseSettingsPut(); });
  server.on("/api/v1/time", HTTP_GET, [this]() { if (Authorized()) HandleTimeGet(); });
  server.on("/api/v1/time", HTTP_POST, [this]() { if (Authorized()) HandleTimePost(); });
  server.on("/api/v1/relay/test", HTTP_POST, [this]() { if (Authorized()) HandleRelayTest(); });
  server.on("/api/v1/diag/pins", HTTP_GET, [this]() { if (Authorized()) HandlePinScan(); });
  server.on("/api/v1/diag/drive", HTTP_POST, [this]() { if (Authorized()) HandlePinDrive(); });
  server.on("/api/v1/system/restart", HTTP_POST, [this]() { if (Authorized()) HandleRestart(); });
  server.on("/api/v1/system/factory-reset", HTTP_POST, [this]() { if (Authorized()) HandleFactoryReset(); });
  server.on("/api/v1/network", HTTP_PUT, [this]() { if (Authorized()) HandleNetworkUpdate(); });
  server.on("/api/v1/ota/status", HTTP_GET, [this]() { if (Authorized()) HandleOtaStatus(); });
  server.on("/api/v1/ota/cloud", HTTP_POST, [this]() { if (Authorized()) HandleOtaCloud(); });
  server.on("/api/v1/access", HTTP_PUT, [this]() { if (Authorized()) HandleAccessPut(); });
  server.on("/update", HTTP_POST, [this]() { HandleUpdateDone(); },
            [this]() { HandleUpdateUpload(); });
  // The phone app runs from another origin (http://localhost in the WebView):
  // every reply carries Access-Control-Allow-Origin, and preflights are answered here.
  // The access key header must be collected to be readable by Authorized().
  static const char *kHeaders[] = {"X-Access-Key"};
  server.collectHeaders(kHeaders, 1);
  server.enableCORS(true);
  server.onNotFound([this]() { HandleNotFound(); });
  server.begin();
  return true;
}

namespace {
int gDrivenPin = -1;          // pin-finder: pin held LOW, released at gDriveUntilMs
uint32_t gDriveUntilMs = 0;
}  // namespace

// Access PIN: when set, every API call except GET /api/v1/device must carry the key.
bool WebServerService::Authorized() {
  if (accesspin::Matches(Server().header("X-Access-Key"))) return true;
  Server().send(401, "application/json", "{\"status\":\"pin_required\"}");
  return false;
}

// PUT /api/v1/access {"key":"<64 hex>"} sets the PIN key, {"key":""} removes it.
void WebServerService::HandleAccessPut() {
  StaticJsonDocument<192> doc;
  if (deserializeJson(doc, Server().arg("plain")) != DeserializationError::Ok || !doc["key"].is<const char *>()) {
    Server().send(400, "application/json", "{\"status\":\"bad_request\"}");
    return;
  }
  String key = doc["key"].as<const char *>();
  key.toLowerCase();
  if (!accesspin::Set(key)) {
    Server().send(400, "application/json", "{\"status\":\"bad_key\"}");
    return;
  }
  Server().send(200, "application/json", accesspin::IsSet() ? "{\"pinRequired\":true}" : "{\"pinRequired\":false}");
}

void WebServerService::Tick() {
  Server().handleClient();
  if (gDrivenPin >= 0 && static_cast<int32_t>(millis() - gDriveUntilMs) >= 0) {
    pinMode(gDrivenPin, INPUT_PULLUP);
    gDrivenPin = -1;
  }
}

// Wiring finder. GET /api/v1/diag/pins: level of every free pad (pull-up on, 1 = open,
// 0 = to GND) so a button shows which pad it is really on. POST /api/v1/diag/drive?gpio=N:
// that free pad LOW for 3 s, to find the pad a low-trigger relay input is on.
// Pads in use (RF 3/4, LEDs 5/8, relay 7, reset 0, USB 18/19) are read only / not driven.
namespace {
constexpr int kFreePads[] = {1, 2, 6, 9, 10, 20, 21};
bool IsFreePad(int gpio) {
  for (int p : kFreePads) if (p == gpio) return true;
  return false;
}
}  // namespace

void WebServerService::HandlePinScan() {
  StaticJsonDocument<512> doc;
  JsonObject levels = doc.createNestedObject("levels");
  for (int p : kFreePads) {
    if (p != gDrivenPin) pinMode(p, INPUT_PULLUP);
    levels[String(p)] = digitalRead(p);
  }
  levels["0"] = digitalRead(0);   // reset button pad (already a pull-up input)
  doc["note"] = "1 = open, 0 = connected to GND";
  String out;
  serializeJson(doc, out);
  Server().send(200, "application/json", out);
}

void WebServerService::HandlePinDrive() {
  const int gpio = Server().hasArg("gpio") ? Server().arg("gpio").toInt() : -1;
  if (!IsFreePad(gpio)) {
    Server().send(400, "application/json", "{\"status\":\"not_a_free_pad\"}");
    return;
  }
  if (gDrivenPin >= 0) pinMode(gDrivenPin, INPUT_PULLUP);
  digitalWrite(gpio, LOW);
  pinMode(gpio, OUTPUT);
  digitalWrite(gpio, LOW);
  gDrivenPin = gpio;
  gDriveUntilMs = millis() + 3000;
  Server().send(200, "application/json", "{\"status\":\"low_for_3s\"}");
}

void WebServerService::HandleNotFound() {
  auto &server = Server();
  if (server.method() == HTTP_OPTIONS) {
    server.sendHeader("Access-Control-Allow-Methods", "GET, POST, PUT, DELETE, OPTIONS");
    server.sendHeader("Access-Control-Allow-Headers", "Content-Type, X-Access-Key");
    server.sendHeader("Access-Control-Max-Age", "600");
    server.send(204);
    return;
  }
  server.send(404, "application/json", "{\"status\":\"not_found\"}");
}

void WebServerService::RecordRfObservation(
    const rf::ReceiverEvent &receiverEvent, const remotes::RemoteEvent *remoteEvent,
    uint32_t nowMs) {
  const bool hasMappedRemote =
      remoteEvent != nullptr &&
      remoteEvent->type == remotes::RemoteEventType::kMappedRemote;
  if (lastRfObservation_.valid &&
      receiverEvent.type == rf::ReceiverEventType::kDecodeFailed &&
      !hasMappedRemote &&
      lastRfObservation_.receiverEvent.type != rf::ReceiverEventType::kDecodeFailed &&
      nowMs - lastRfObservation_.observedAtMs < 300U) {
    return;
  }

  lastRfObservation_.valid = true;
  lastRfObservation_.receiverEvent = receiverEvent;
  lastRfObservation_.remoteEvent = remoteEvent == nullptr ? remotes::RemoteEvent{}
                                                          : *remoteEvent;
  lastRfObservation_.observedAtMs = nowMs;
}

void WebServerService::HandleIndex() {
  File file = LittleFS.open("/index.html", FILE_READ);
  if (!file) {
    Server().send(404, "text/plain", "index.html missing");
    return;
  }
  Server().streamFile(file, "text/html");
  file.close();
}

void WebServerService::PublishSystemEvent(const events::SystemEvent &event) {
  mqttService_.PublishSystemEvent(configManager_.settings(), event);
  espNowService_.PublishSystemEvent(event);
}

}  // namespace web
