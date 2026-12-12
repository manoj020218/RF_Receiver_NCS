#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>

#include "app/BootManager.h"
#include "board/BoardConfig.h"
#include "calls/CallManager.h"
#include "config/ConfigManager.h"
#include "esp_err.h"
#include "identity/ProductIdentity.h"
#include "remotes/RemoteService.h"
#include "rf/RfReceiver.h"

#if defined(JNX_RECEIVER_STARTUP_DIAG)

namespace {

constexpr uint8_t kStatusLedGpio = 8;
constexpr uint32_t kStatusPrintMs = 5000;

WebServer gServer(80);
app::BootManager gBootManager;
config::ConfigManager gConfigManager;
rf::RfReceiver gRfReceiver;
remotes::RemoteService gRemoteService;
calls::CallManager gCallManager;

char gApSsid[32]{};
char gApPassword[16]{};
uint32_t gLastStatusMs = 0;
bool gApStarted = false;

struct DiagState {
  esp_err_t bootErr = ESP_FAIL;
  bool configOk = false;
  bool rfOk = false;
  bool remoteOk = false;
  bool callOk = false;
  bool ran = false;
} gDiag;

void PrintStatus() {
  Serial.printf(
      "[RX-DIAG] SSID=%s apStarted=%d ip=%s bootErr=%s config=%d rf=%d remote=%d call=%d\n",
      gApSsid, gApStarted ? 1 : 0, WiFi.softAPIP().toString().c_str(),
      esp_err_to_name(gDiag.bootErr), gDiag.configOk ? 1 : 0, gDiag.rfOk ? 1 : 0,
      gDiag.remoteOk ? 1 : 0, gDiag.callOk ? 1 : 0);
}

void HandleRoot() {
  String body;
  body.reserve(512);
  body += "receiver_startup_diag\n";
  body += "product=";
  body += identity::GetProductIdentity().productName;
  body += "\nssid=";
  body += gApSsid;
  body += "\nip=";
  body += WiFi.softAPIP().toString();
  body += "\nap_started=";
  body += gApStarted ? "1" : "0";
  body += "\nboot=";
  body += esp_err_to_name(gDiag.bootErr);
  body += "\nconfig=";
  body += gDiag.configOk ? "ok" : "fail";
  body += "\nrf=";
  body += gDiag.rfOk ? "ok" : "fail";
  body += "\nremote=";
  body += gDiag.remoteOk ? "ok" : "fail";
  body += "\ncall=";
  body += gDiag.callOk ? "ok" : "fail";

  if (gDiag.bootErr == ESP_OK) {
    const auto &identity = gBootManager.device_identity();
    body += "\ndevice_id=";
    body += identity.deviceId;
    body += "\nreceiver_ap_ssid=";
    body += identity.accessPointSsid;
    body += "\nreceiver_mdns=";
    body += identity.mdnsHost;
    body += ".local";
  }

  gServer.send(200, "text/plain", body);
}

void StartAccessPoint() {
  const uint64_t mac = ESP.getEfuseMac();
  const unsigned suffix = static_cast<unsigned>(mac & 0xFFFFU);
  std::snprintf(gApSsid, sizeof(gApSsid), "JNX-RX-DIAG-%04X", suffix);
  std::snprintf(gApPassword, sizeof(gApPassword), "setup-%04X", suffix);

  WiFi.persistent(false);
  WiFi.disconnect(true, true);
  delay(200);
  WiFi.mode(WIFI_OFF);
  delay(100);
  WiFi.setSleep(false);
  WiFi.mode(WIFI_AP);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);
  delay(100);
  gApStarted = WiFi.softAP(gApSsid, gApPassword, 1, 0, 4);
}

void RunDiagnostics() {
  gDiag.bootErr = gBootManager.Initialize();
  if (gDiag.bootErr != ESP_OK) {
    gDiag.ran = true;
    return;
  }

  gDiag.configOk = gConfigManager.Begin(gBootManager.device_identity());
  gDiag.rfOk = gRfReceiver.Begin(board::kBoardProfile.pins);
  gDiag.remoteOk = gRemoteService.Begin();
  gDiag.callOk = gCallManager.Begin();
  gDiag.ran = true;
}

}  // namespace

void setup() {
  Serial.begin(115200);
  const uint32_t serialWaitStart = millis();
  while (!Serial && millis() - serialWaitStart < 3000) {
    delay(10);
  }

  pinMode(kStatusLedGpio, OUTPUT);
  digitalWrite(kStatusLedGpio, HIGH);

  Serial.println();
  Serial.println("[RX-DIAG] Booting receiver startup diagnostic");

  StartAccessPoint();
  digitalWrite(kStatusLedGpio, gApStarted ? LOW : HIGH);

  gServer.on("/", HTTP_GET, HandleRoot);
  gServer.begin();

  RunDiagnostics();
  PrintStatus();
}

void loop() {
  gServer.handleClient();

  const uint32_t nowMs = millis();
  if (nowMs - gLastStatusMs >= kStatusPrintMs) {
    gLastStatusMs = nowMs;
    PrintStatus();
  }

  delay(20);
}

#endif
