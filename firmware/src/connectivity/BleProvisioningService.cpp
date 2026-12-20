#include "connectivity/BleProvisioningService.h"

#include <cstring>

#include <Arduino.h>
#include <ArduinoJson.h>
#include <NimBLEDevice.h>
#include <WiFi.h>

namespace connectivity {

namespace {

constexpr char kProvisionServiceUuid[] = "FF00";
constexpr char kProvisionWriteUuid[] = "FF01";
constexpr char kProvisionStatusUuid[] = "FF02";

BleProvisioningService *gService = nullptr;
config::ConfigManager *gConfigManager = nullptr;
WifiManager *gWifiManager = nullptr;
NimBLECharacteristic *gStatus = nullptr;
bool gActive = false;

bool IsAllowedProvisionKey(const char *key) {
  return std::strcmp(key, "wifiSsid") == 0 || std::strcmp(key, "ssid") == 0 ||
         std::strcmp(key, "wifiPassword") == 0 ||
         std::strcmp(key, "password") == 0 ||
         std::strcmp(key, "clearWifi") == 0 ||
         std::strcmp(key, "apRecovery") == 0;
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
  gStatus->setValue(value.c_str());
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

  NimBLEDevice::init(std::string(deviceIdentity.bleProvisioningName));
  NimBLEServer *server = NimBLEDevice::createServer();
  NimBLEService *deviceInfo = server->createService("180A");
  NimBLEService *provision = server->createService(kProvisionServiceUuid);

  deviceInfo->createCharacteristic("2A25", NIMBLE_PROPERTY::READ)
      ->setValue(deviceIdentity.macAddress);
  gStatus = provision->createCharacteristic(kProvisionStatusUuid,
                                            NIMBLE_PROPERTY::READ | NIMBLE_PROPERTY::NOTIFY);
  SetProvisionStatus("ready");
  provision->createCharacteristic(kProvisionWriteUuid, NIMBLE_PROPERTY::WRITE)
      ->setCallbacks(new ProvisionCallbacks());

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

void BleProvisioningService::Tick() {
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
