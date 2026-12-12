#include "connectivity/WifiManager.h"

#include <Arduino.h>
#include <WiFi.h>
#include <esp_wifi.h>

#include <cstring>
#include <cstdio>

#include "config/TestBuildConfig.h"

namespace connectivity {

namespace {

constexpr int8_t kWifiTxPowerQuarterDbm = 34;  // 8.5 dBm per ESP-IDF units.
constexpr uint32_t kStationReconnectMs = 30000;
constexpr char kDefaultAccessPointPassword[] = "1234567890";

void ApplyWifiTxPower() {
  const esp_err_t result = esp_wifi_set_max_tx_power(kWifiTxPowerQuarterDbm);
  if (result != ESP_OK) {
    Serial.printf("[WIFI] Failed to set TX power: %d\n", static_cast<int>(result));
    return;
  }

  Serial.println("[WIFI] TX power set to 8.5 dBm");
}

}  // namespace

bool WifiManager::Begin(const identity::DeviceIdentity &deviceIdentity,
                        const config::ReceiverSettings &settings) {
  std::snprintf(hostName_, sizeof(hostName_), "%s", deviceIdentity.mdnsHost);
  std::snprintf(accessPointSsid_, sizeof(accessPointSsid_), "%s",
                deviceIdentity.accessPointSsid);
  const size_t idLength = std::strlen(deviceIdentity.deviceId);
  const char *suffix =
      idLength >= 4 ? deviceIdentity.deviceId + idLength - 4 : deviceIdentity.deviceId;
  (void)suffix;
  std::snprintf(accessPointPassword_, sizeof(accessPointPassword_), "%s",
                kDefaultAccessPointPassword);

  if (config::kAlwaysOnAccessPoint) {
    WiFi.persistent(false);
    if (config::kUseProbeStyleWifiStartup) {
      WiFi.disconnect(true, true);
      delay(200);
      WiFi.mode(WIFI_OFF);
      delay(100);
      WiFi.setSleep(false);
    } else {
      WiFi.mode(WIFI_OFF);
      delay(50);
    }
  }
  WiFi.setHostname(hostName_);
  ApplySettings(settings);
  if (config::kAlwaysOnAccessPoint) {
    return true;
  }

  if (stationSsid_[0] == '\0') {
    StartAccessPoint();
    return true;
  }

  StartStation();
  return true;
}

void WifiManager::Tick() {
  if (config::kForceAccessPointOnly) {
    return;
  }

  if (stationSsid_[0] == '\0') {
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    return;
  }

  const uint32_t nowMs = millis();
  if (config::kAlwaysOnAccessPoint) {
    if (nowMs - lastStationAttemptMs_ > kStationReconnectMs) {
      StartStation();
    }
    return;
  }

  if (!accessPointMode_ && nowMs - lastStationAttemptMs_ > 15000) {
    StartAccessPoint();
  }

  if (nowMs - lastStationAttemptMs_ > kStationReconnectMs) {
    StartStation();
  }
}

void WifiManager::ApplySettings(const config::ReceiverSettings &settings) {
  std::snprintf(stationSsid_, sizeof(stationSsid_), "%s", settings.wifiSsid);
  std::snprintf(stationPassword_, sizeof(stationPassword_), "%s",
                settings.wifiPassword);

  if (config::kAlwaysOnAccessPoint) {
    StartAccessPoint();
    if (config::kForceAccessPointOnly || stationSsid_[0] == '\0') {
      return;
    }

    StartStation();
    return;
  }

  if (stationSsid_[0] != '\0') {
    StartStation();
    return;
  }

  StartAccessPoint();
}

bool WifiManager::IsAccessPointMode() const { return accessPointMode_; }
bool WifiManager::IsStationConnected() const { return WiFi.status() == WL_CONNECTED; }
const char *WifiManager::HostName() const { return hostName_; }
const char *WifiManager::AccessPointSsid() const { return accessPointSsid_; }
const char *WifiManager::StationSsid() const { return stationSsid_; }
const char *WifiManager::AccessPointPassword() const { return accessPointPassword_; }

void WifiManager::StartAccessPoint() {
  if (config::kUseProbeStyleWifiStartup) {
    WiFi.mode(WIFI_AP);
    WiFi.setTxPower(WIFI_POWER_8_5dBm);
    delay(100);
    const bool started = WiFi.softAP(accessPointSsid_, accessPointPassword_, 1, 0, 4);
    accessPointMode_ = started;
    Serial.printf("[WIFI] Probe-style AP started=%d ssid=%s ip=%s\n",
                  started ? 1 : 0, accessPointSsid_,
                  WiFi.softAPIP().toString().c_str());
    return;
  }

  if (config::kAlwaysOnAccessPoint) {
    const wifi_mode_t mode = stationSsid_[0] == '\0' ? WIFI_AP : WIFI_AP_STA;
    WiFi.mode(mode);
  } else {
    WiFi.mode(WIFI_AP_STA);
  }
  ApplyWifiTxPower();
  WiFi.softAP(accessPointSsid_, accessPointPassword_);
  accessPointMode_ = true;
}

void WifiManager::StartStation() {
  if (config::kForceAccessPointOnly) {
    return;
  }

  if (config::kAlwaysOnAccessPoint) {
    WiFi.mode(WIFI_AP_STA);
  } else {
    WiFi.mode(WIFI_STA);
  }
  ApplyWifiTxPower();
  WiFi.begin(stationSsid_, stationPassword_);
  lastStationAttemptMs_ = millis();
  accessPointMode_ = config::kAlwaysOnAccessPoint;
}

}  // namespace connectivity
