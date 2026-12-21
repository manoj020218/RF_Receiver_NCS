#include "connectivity/BleProvisioningService.h"

#include <cstring>
#include <string>

#include <Arduino.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>
#include <WiFi.h>
#include <esp_bt.h>

namespace connectivity {

namespace {

constexpr char kProvisionServiceUuid[] = "FF00";
constexpr char kProvisionWriteUuid[] = "FF01";
constexpr char kProvisionStatusUuid[] = "FF02";
constexpr char kProvisionNetworksUuid[] = "FF03";  // 0.3.1: Wi-Fi networks the receiver can see
constexpr size_t kMaxNetworks = 15;
// Bluetooth is only for Wi-Fi setup and holds a lot of RAM (with the cloud TLS session the web
// server could not accept connections any more). Off 60 s after joining Wi-Fi (never while a phone is connected over Bluetooth); back on after 2 min without Wi-Fi.
constexpr uint32_t kBleOffAfterWifiMs = 60UL * 1000UL;  // never while a phone is connected
constexpr uint32_t kBleOnAfterNoWifiMs = 2UL * 60UL * 1000UL;
// A phone left connected (e.g. a BLE scanner app) must not keep Bluetooth on for ever.
constexpr uint32_t kBleForceOffAfterWifiMs = 5UL * 60UL * 1000UL;
const identity::DeviceIdentity *gIdentity = nullptr;
uint32_t gWifiSinceMs = 0;    // station connected since (0 = not connected)
uint32_t gNoWifiSinceMs = 0;  // station disconnected since (0 = connected)
// After the first stop the radio controller's RAM is given back to the heap for good
// (about 30+ KB); Bluetooth then only comes back with a restart.
bool gControllerReleased = false;
uint32_t gKickedAtMs = 0;  // force-off: phones were asked to disconnect at this time

BleProvisioningService *gService = nullptr;
config::ConfigManager *gConfigManager = nullptr;
WifiManager *gWifiManager = nullptr;
NimBLECharacteristic *gStatus = nullptr;
NimBLECharacteristic *gNetworks = nullptr;
bool gScanRequested = false;  // set from the BLE callback, run from Tick()
bool gScanRunning = false;
bool gActive = false;

bool IsAllowedProvisionKey(const char *key) {
  return std::strcmp(key, "wifiSsid") == 0 || std::strcmp(key, "ssid") == 0 ||
         std::strcmp(key, "wifiPassword") == 0 ||
         std::strcmp(key, "password") == 0 ||
         std::strcmp(key, "clearWifi") == 0 ||
         std::strcmp(key, "apRecovery") == 0 ||
         std::strcmp(key, "scan") == 0;
}

bool ContainsOnlyAllowedKeys(JsonObjectConst object) {
  for (JsonPairConst pair : object) {
    if (!IsAllowedProvisionKey(pair.key().c_str())) {
      return false;
    }
  }
  return true;
}

void SetProvisionStatus(const char *status, const char *message = nullptr,
                        const char *ip = nullptr) {
  if (gStatus == nullptr) {
    return;
  }

  StaticJsonDocument<256> payload;
  payload["status"] = status;
  payload["mode"] = "wifi_only";
  payload["apRecoverySupported"] = true;
  if (message != nullptr && message[0] != '\0') {
    payload["message"] = message;
  }
  if (ip != nullptr && ip[0] != '\0') {
    payload["ip"] = ip;   // 0.3.0: the app reaches the receiver here after setup
  }

  String value;
  serializeJson(payload, value);
  // std::string, not c_str(): NimBLE 1.x setValue(const T&) would copy the 4-byte pointer itself.
  gStatus->setValue(std::string(value.c_str(), value.length()));
  gStatus->notify();
}

class ProvisionCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic *characteristic) override {
    if (gService == nullptr) return;
    const std::string value = characteristic->getValue();
    const bool ok = gService->ApplyJson(value.c_str());
    if (!ok) {
      SetProvisionStatus("invalid", "wifi_only_fields_expected");
    }
  }
};

}  // namespace

bool BleProvisioningService::Begin(const identity::DeviceIdentity &deviceIdentity,
                                   config::ConfigManager &configManager,
                                   WifiManager &wifiManager) {
  gService = this;
  gConfigManager = &configManager;
  gWifiManager = &wifiManager;
  gIdentity = &deviceIdentity;
  return Start();
}

bool BleProvisioningService::Start() {
  if (gActive || gIdentity == nullptr) return gActive;
  const identity::DeviceIdentity &deviceIdentity = *gIdentity;
  NimBLEDevice::init(std::string(deviceIdentity.bleProvisioningName));
  NimBLEServer *server = NimBLEDevice::createServer();
  NimBLEService *deviceInfo = server->createService("180A");
  NimBLEService *provision = server->createService(kProvisionServiceUuid);

  deviceInfo->createCharacteristic("2A25", NIMBLE_PROPERTY::READ)
      ->setValue(std::string(deviceIdentity.macAddress));
  gStatus = provision->createCharacteristic(kProvisionStatusUuid,
                                            NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  SetProvisionStatus("ready");
  provision->createCharacteristic(kProvisionWriteUuid, NIMBLE_PROPERTY::WRITE)
      ->setCallbacks(new ProvisionCallbacks());
  gNetworks = provision->createCharacteristic(kProvisionNetworksUuid, NIMBLE_PROPERTY::READ);
  gNetworks->setValue(std::string("[]"));

  deviceInfo->start();
  provision->start();
  NimBLEAdvertising *advertising = NimBLEDevice::getAdvertising();
  advertising->setName(deviceIdentity.bleProvisioningName);
  advertising->addServiceUUID(deviceInfo->getUUID());
  advertising->addServiceUUID(provision->getUUID());
  advertising->setScanResponse(true);
  gActive = advertising->start();
  return gActive;
}

void BleProvisioningService::Stop() {
  if (!gActive) return;
  gActive = false;
  gKickedAtMs = 0;
  gStatus = nullptr;
  gNetworks = nullptr;
  gScanRequested = false;
  NimBLEDevice::deinit(true);  // frees the Bluetooth stack's RAM
}

void BleProvisioningService::TickLifecycle(uint32_t nowMs) {
  if (gWifiManager == nullptr || gIdentity == nullptr) return;
  const bool wifi = gWifiManager->IsStationConnected();
  if (wifi) {
    gNoWifiSinceMs = 0;
    if (gWifiSinceMs == 0) gWifiSinceMs = nowMs;
    if (!gActive) return;   // already off: the NimBLE server no longer exists (0.4.6 crashed here)
    const uint32_t onWifiMs = nowMs - gWifiSinceMs;
    const bool phoneConnected = NimBLEDevice::getServer()->getConnectedCount() > 0;
    if (gActive && phoneConnected && onWifiMs >= kBleForceOffAfterWifiMs) {
      // Shutting Bluetooth down with a phone still connected crashed the receiver:
      // disconnect it first, then stop once it is gone (or 3 s later).
      if (gKickedAtMs == 0) {
        gKickedAtMs = nowMs;
        NimBLEDevice::getAdvertising()->stop();
        NimBLEServer *server = NimBLEDevice::getServer();
        for (uint16_t handle : server->getPeerDevices()) server->disconnect(handle);
        return;
      }
      if (nowMs - gKickedAtMs < 3000) return;
    }
    if (gActive && !gScanRunning && onWifiMs >= kBleOffAfterWifiMs &&
        (!NimBLEDevice::getServer()->getConnectedCount() || gKickedAtMs != 0)) {
      Stop();
      gControllerReleased = esp_bt_controller_mem_release(ESP_BT_MODE_BTDM) == ESP_OK;
    }
  } else {
    gWifiSinceMs = 0;
    if (gNoWifiSinceMs == 0) gNoWifiSinceMs = nowMs;
    if (!gActive && nowMs - gNoWifiSinceMs >= kBleOnAfterNoWifiMs) {
      // Wi-Fi gone for 2 min: Bluetooth back for setup. Once its RAM was released that
      // needs a restart (open calls are kept over a restart).
      if (gControllerReleased) ESP.restart();
      else Start();
    }
  }
}

void BleProvisioningService::Tick() {
  TickLifecycle(millis());
  if (!gActive) return;
  TickNetworkScan();
  // Tell the phone when the receiver is on the Wi-Fi, and at which address.
  static uint32_t lastCheckMs = 0;
  static uint32_t lastIp = 0;
  const uint32_t nowMs = millis();
  if (!gActive || gWifiManager == nullptr || nowMs - lastCheckMs < 1000) return;
  lastCheckMs = nowMs;
  const uint32_t ip = gWifiManager->IsStationConnected()
                          ? static_cast<uint32_t>(WiFi.localIP())
                          : 0;
  if (ip == lastIp) return;
  lastIp = ip;
  if (ip != 0) {
    SetProvisionStatus("connected", nullptr, WiFi.localIP().toString().c_str());
  } else {
    SetProvisionStatus("ready");
  }
}

// {"scan":true} from the phone: list the Wi-Fi networks this receiver can hear (2.4 GHz only, by nature
// of the radio), strongest first, so the phone can offer them instead of asking the user to type a name.
// The scan runs asynchronously from Tick(), never inside the BLE callback.
void BleProvisioningService::TickNetworkScan() {
  if (gNetworks == nullptr) return;
  if (gScanRequested && !gScanRunning) {
    gScanRequested = false;
    // Scanning needs the station side of the radio; switch it on next to the hotspot if needed.
    if (WiFi.getMode() == WIFI_MODE_NULL) WiFi.mode(WIFI_STA);
    else if (WiFi.getMode() == WIFI_MODE_AP) WiFi.mode(WIFI_MODE_APSTA);
    WiFi.scanDelete();
    gScanRunning = WiFi.scanNetworks(/*async=*/true, /*show_hidden=*/false) == WIFI_SCAN_RUNNING;
    if (!gScanRunning) SetProvisionStatus("networks", "scan_failed");
    return;
  }
  if (!gScanRunning) return;
  const int16_t count = WiFi.scanComplete();
  if (count == WIFI_SCAN_RUNNING) return;
  gScanRunning = false;

  StaticJsonDocument<1024> doc;
  JsonArray list = doc.to<JsonArray>();
  for (int16_t i = 0; i < count && list.size() < kMaxNetworks; ++i) {
    const String ssid = WiFi.SSID(i);
    if (ssid.length() == 0) continue;
    bool duplicate = false;  // same name from several access points: keep the strongest (scan is sorted)
    for (JsonArrayConst entry : list) {
      if (ssid == entry[0].as<const char *>()) { duplicate = true; break; }
    }
    if (duplicate) continue;
    JsonArray entry = list.createNestedArray();
    entry.add(ssid);
    entry.add(WiFi.RSSI(i));
    entry.add(WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
  }
  if (count > 0) WiFi.scanDelete();
  String value;
  serializeJson(doc, value);
  gNetworks->setValue(std::string(value.c_str(), value.length()));
  SetProvisionStatus("networks", count < 0 ? "scan_failed" : nullptr);
}

bool BleProvisioningService::IsActive() const { return gActive; }

bool BleProvisioningService::ApplyJson(const char *payload) {
  StaticJsonDocument<512> doc;
  if (deserializeJson(doc, payload) != DeserializationError::Ok ||
      gConfigManager == nullptr || gWifiManager == nullptr) {
    return false;
  }

  const JsonObjectConst request = doc.as<JsonObjectConst>();
  if (!ContainsOnlyAllowedKeys(request)) {
    return false;
  }
  if (request["scan"] | false) {
    gScanRequested = true;
    SetProvisionStatus("scanning");
    return true;
  }

  auto settings = gConfigManager->settings();
  const bool hasWifiSsid =
      request.containsKey("wifiSsid") || request.containsKey("ssid");
  const bool hasWifiPassword =
      request.containsKey("wifiPassword") || request.containsKey("password");
  bool apRecovery = request["clearWifi"] | request["apRecovery"] | false;
  bool touched = false;

  const char *wifiSsid = request["wifiSsid"] | "";
  if (wifiSsid[0] == '\0') {
    wifiSsid = request["ssid"] | "";
  }
  if (hasWifiSsid) {
    strlcpy(settings.wifiSsid, wifiSsid, sizeof(settings.wifiSsid));
    touched = true;
    if (settings.wifiSsid[0] == '\0') {
      apRecovery = true;
    }
  }

  if (hasWifiPassword) {
    const char *wifiPassword = request["wifiPassword"] | "";
    if (wifiPassword[0] == '\0') {
      wifiPassword = request["password"] | "";
    }
    strlcpy(settings.wifiPassword, wifiPassword, sizeof(settings.wifiPassword));
    touched = true;
  }

  if (apRecovery) {
    settings.wifiSsid[0] = '\0';
    settings.wifiPassword[0] = '\0';
    touched = true;
  }

  if (!touched) {
    return false;
  }

  if (!gConfigManager->Save(settings)) return false;
  gWifiManager->ApplySettings(settings);
  SetProvisionStatus(apRecovery ? "ap_recovery_applied" : "applied");
  return true;
}

}  // namespace connectivity
