#include <Arduino.h>
#include <LittleFS.h>
#include <WebServer.h>
#include <WiFi.h>

#include <memory>

#include "app/BootManager.h"
#include "board/BoardConfig.h"
#include "calls/CallManager.h"
#include "config/ConfigManager.h"
#include "config/Defaults.h"
#include "esp_err.h"
#include "identity/DeviceIdentity.h"
#include "identity/ProductIdentity.h"
#include "nvs_flash.h"
#include "remotes/RemoteService.h"
#include "rf/RfReceiver.h"
#include "storage/LittleFsStore.h"
#include "storage/NvsStore.h"
#include "storage/StorageMigrator.h"

#if defined(JNX_RECEIVER_MANUAL_STAGE_DIAG)

namespace {

constexpr uint8_t kStatusLedGpio = 8;
constexpr uint32_t kStatusPrintMs = 5000;

WebServer gServer(80);

std::unique_ptr<app::BootManager> gBootManager;
std::unique_ptr<config::ConfigManager> gConfigManager;
std::unique_ptr<rf::RfReceiver> gRfReceiver;
std::unique_ptr<remotes::RemoteService> gRemoteService;
std::unique_ptr<calls::CallManager> gCallManager;

char gApSsid[32]{};
char gApPassword[16]{};
uint32_t gLastStatusMs = 0;
bool gApStarted = false;

struct DiagState {
  esp_err_t bootErr = ESP_FAIL;
  bool bootOk = false;
  bool configOk = false;
  bool rfOk = false;
  bool remoteOk = false;
  bool callOk = false;
} gDiag;

struct BootBreakdownState {
  bool ran = false;
  esp_err_t nvsInitErr = ESP_FAIL;
  esp_err_t nvsEraseErr = ESP_OK;
  esp_err_t nvsRetryErr = ESP_OK;
  bool littleFsOk = false;
  storage::MigrationResult schema{false, false, 0};
  esp_err_t identityErr = ESP_FAIL;
  identity::DeviceIdentity deviceIdentity{};
} gBootBreakdown;

void ResetBootBreakdown() {
  gBootBreakdown = {};
  gBootBreakdown.nvsInitErr = ESP_FAIL;
  gBootBreakdown.identityErr = ESP_FAIL;
}

bool RunBootBreakdown() {
  ResetBootBreakdown();
  gBootBreakdown.ran = true;

  LittleFS.end();
  nvs_flash_deinit();

  gBootBreakdown.nvsInitErr = nvs_flash_init();
  if (gBootBreakdown.nvsInitErr == ESP_ERR_NVS_NO_FREE_PAGES ||
      gBootBreakdown.nvsInitErr == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    gBootBreakdown.nvsEraseErr = nvs_flash_erase();
    if (gBootBreakdown.nvsEraseErr != ESP_OK) {
      return false;
    }
    gBootBreakdown.nvsRetryErr = nvs_flash_init();
  } else {
    gBootBreakdown.nvsRetryErr = gBootBreakdown.nvsInitErr;
  }

  if (gBootBreakdown.nvsRetryErr != ESP_OK) {
    return false;
  }

  storage::LittleFsStore littleFsStore;
  gBootBreakdown.littleFsOk =
      littleFsStore.Begin(config::kLittleFsFormatOnFail);
  if (!gBootBreakdown.littleFsOk) {
    return false;
  }

  storage::NvsStore nvsStore;
  storage::StorageMigrator migrator{nvsStore};
  gBootBreakdown.schema =
      migrator.EnsureSchema(config::kStorageSchemaVersion);
  if (!gBootBreakdown.schema.success) {
    return false;
  }

  gBootBreakdown.identityErr =
      identity::LoadDeviceIdentity(gBootBreakdown.deviceIdentity);
  return gBootBreakdown.identityErr == ESP_OK;
}

void PrintStatus() {
  Serial.printf(
      "[RX-MANUAL-DIAG] SSID=%s apStarted=%d ip=%s boot=%s nvs=%s retry=%s littlefs=%d schema=%d identity=%s config=%d rf=%d remote=%d call=%d\n",
      gApSsid, gApStarted ? 1 : 0, WiFi.softAPIP().toString().c_str(),
      esp_err_to_name(gDiag.bootErr), esp_err_to_name(gBootBreakdown.nvsInitErr),
      esp_err_to_name(gBootBreakdown.nvsRetryErr),
      gBootBreakdown.littleFsOk ? 1 : 0, gBootBreakdown.schema.success ? 1 : 0,
      esp_err_to_name(gBootBreakdown.identityErr), gDiag.configOk ? 1 : 0,
      gDiag.rfOk ? 1 : 0, gDiag.remoteOk ? 1 : 0, gDiag.callOk ? 1 : 0);
}

bool EnsureBoot() {
  if (gDiag.bootOk) {
    return true;
  }

  const bool breakdownOk = RunBootBreakdown();

  if (!gBootManager) {
    gBootManager = std::make_unique<app::BootManager>();
  }

  gDiag.bootErr = gBootManager->Initialize();
  gDiag.bootOk = gDiag.bootErr == ESP_OK;
  if (!gDiag.bootOk && breakdownOk) {
    gDiag.bootErr = ESP_ERR_INVALID_STATE;
  }
  return gDiag.bootOk;
}

bool EnsureConfig() {
  if (gDiag.configOk) {
    return true;
  }
  if (!EnsureBoot()) {
    return false;
  }

  if (!gConfigManager) {
    gConfigManager = std::make_unique<config::ConfigManager>();
  }

  gDiag.configOk = gConfigManager->Begin(gBootManager->device_identity());
  return gDiag.configOk;
}

bool EnsureRf() {
  if (gDiag.rfOk) {
    return true;
  }
  if (!EnsureConfig()) {
    return false;
  }

  if (!gRfReceiver) {
    gRfReceiver = std::make_unique<rf::RfReceiver>();
  }

  gDiag.rfOk = gRfReceiver->Begin(board::kBoardProfile.pins);
  return gDiag.rfOk;
}

bool EnsureRemote() {
  if (gDiag.remoteOk) {
    return true;
  }
  if (!EnsureRf()) {
    return false;
  }

  if (!gRemoteService) {
    gRemoteService = std::make_unique<remotes::RemoteService>();
  }

  gDiag.remoteOk = gRemoteService->Begin();
  return gDiag.remoteOk;
}

bool EnsureCall() {
  if (gDiag.callOk) {
    return true;
  }
  if (!EnsureRemote()) {
    return false;
  }

  if (!gCallManager) {
    gCallManager = std::make_unique<calls::CallManager>();
  }

  gDiag.callOk = gCallManager->Begin();
  return gDiag.callOk;
}

void SendPage() {
  String body;
  body.reserve(2048);
  body += "<html><body><h1>Receiver Manual Stage Diagnostic</h1>";
  body += "<p>Product: ";
  body += identity::GetProductIdentity().productName;
  body += "</p><p>SSID: ";
  body += gApSsid;
  body += "</p><p>Password: ";
  body += gApPassword;
  body += "</p><p>IP: ";
  body += WiFi.softAPIP().toString();
  body += "</p><p>AP started: ";
  body += gApStarted ? "yes" : "no";
  body += "</p><p>boot: ";
  body += esp_err_to_name(gDiag.bootErr);
  body += "</p><p>boot_nvs_init: ";
  body += esp_err_to_name(gBootBreakdown.nvsInitErr);
  body += "</p><p>boot_nvs_retry: ";
  body += esp_err_to_name(gBootBreakdown.nvsRetryErr);
  body += "</p><p>boot_littlefs: ";
  body += gBootBreakdown.littleFsOk ? "ok" : "fail";
  body += "</p><p>boot_schema: ";
  body += gBootBreakdown.schema.success ? "ok" : "fail";
  body += "</p><p>boot_identity: ";
  body += esp_err_to_name(gBootBreakdown.identityErr);
  body += "</p><p>config: ";
  body += gDiag.configOk ? "ok" : "pending";
  body += "</p><p>rf: ";
  body += gDiag.rfOk ? "ok" : "pending";
  body += "</p><p>remote: ";
  body += gDiag.remoteOk ? "ok" : "pending";
  body += "</p><p>call: ";
  body += gDiag.callOk ? "ok" : "pending";
  body += "</p>";

  if (gDiag.bootOk) {
    const auto &deviceIdentity = gBootManager->device_identity();
    body += "<p>device_id: ";
    body += deviceIdentity.deviceId;
    body += "</p><p>receiver_ap_ssid: ";
    body += deviceIdentity.accessPointSsid;
    body += "</p><p>receiver_mdns: ";
    body += deviceIdentity.mdnsHost;
    body += ".local</p>";
  }

  body += "<p><a href=\"/boot\">Run boot</a></p>";
  body += "<p><a href=\"/config\">Run config</a></p>";
  body += "<p><a href=\"/rf\">Run rf</a></p>";
  body += "<p><a href=\"/remote\">Run remote</a></p>";
  body += "<p><a href=\"/call\">Run call</a></p>";
  body += "<p><a href=\"/all\">Run all</a></p>";
  body += "</body></html>";

  gServer.send(200, "text/html", body);
}

void HandleStep(const char *name, bool ok) {
  PrintStatus();
  String body;
  body.reserve(256);
  body += name;
  body += '=';
  body += ok ? "ok" : "fail";
  body += "\nssid=";
  body += gApSsid;
  body += "\nip=";
  body += WiFi.softAPIP().toString();
  body += "\nboot=";
  body += esp_err_to_name(gDiag.bootErr);
  body += "\nboot_nvs_init=";
  body += esp_err_to_name(gBootBreakdown.nvsInitErr);
  body += "\nboot_nvs_retry=";
  body += esp_err_to_name(gBootBreakdown.nvsRetryErr);
  body += "\nboot_littlefs=";
  body += gBootBreakdown.littleFsOk ? "ok" : "fail";
  body += "\nboot_schema=";
  body += gBootBreakdown.schema.success ? "ok" : "fail";
  body += "\nboot_identity=";
  body += esp_err_to_name(gBootBreakdown.identityErr);
  body += "\nconfig=";
  body += gDiag.configOk ? "ok" : "pending";
  body += "\nrf=";
  body += gDiag.rfOk ? "ok" : "pending";
  body += "\nremote=";
  body += gDiag.remoteOk ? "ok" : "pending";
  body += "\ncall=";
  body += gDiag.callOk ? "ok" : "pending";
  gServer.send(ok ? 200 : 500, "text/plain", body);
}

void StartAccessPoint() {
  const uint64_t mac = ESP.getEfuseMac();
  const unsigned suffix = static_cast<unsigned>(mac & 0xFFFFU);
  std::snprintf(gApSsid, sizeof(gApSsid), "JNX-RX-MANUAL-%04X", suffix);
  std::snprintf(gApPassword, sizeof(gApPassword), "%s", "1234567890");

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

void ConfigureRoutes() {
  gServer.on("/", HTTP_GET, SendPage);
  gServer.on("/boot", HTTP_GET, []() { HandleStep("boot", EnsureBoot()); });
  gServer.on("/config", HTTP_GET, []() { HandleStep("config", EnsureConfig()); });
  gServer.on("/rf", HTTP_GET, []() { HandleStep("rf", EnsureRf()); });
  gServer.on("/remote", HTTP_GET,
             []() { HandleStep("remote", EnsureRemote()); });
  gServer.on("/call", HTTP_GET, []() { HandleStep("call", EnsureCall()); });
  gServer.on("/all", HTTP_GET, []() { HandleStep("all", EnsureCall()); });
  gServer.begin();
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
  Serial.println("[RX-MANUAL-DIAG] Booting manual stage diagnostic");

  StartAccessPoint();
  digitalWrite(kStatusLedGpio, gApStarted ? LOW : HIGH);
  ConfigureRoutes();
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
