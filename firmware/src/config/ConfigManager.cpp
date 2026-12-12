#include "config/ConfigManager.h"

#include <cstring>

#include "storage/StorageKeys.h"

namespace config {

namespace {

constexpr uint32_t kSettingsMagic = 0x52464E43UL;
constexpr uint16_t kSettingsVersion = 2;

}  // namespace

bool ConfigManager::Begin(const identity::DeviceIdentity &deviceIdentity) {
  ApplyDefaults(deviceIdentity);

  StoredReceiverSettings blob{};
  if (!nvsStore_.ReadBytes(storage::keys::kConfigNamespace,
                           storage::keys::kSettingsBlob, &blob, sizeof(blob))) {
    return Save(settings_);
  }

  if (blob.magic != kSettingsMagic || blob.version != kSettingsVersion ||
      blob.payloadSize != sizeof(ReceiverSettings) ||
      blob.crc32 != ComputeCrc(blob.payload)) {
    return Save(settings_);
  }

  settings_ = blob.payload;
  Validate(settings_);
  return Save(settings_);
}

bool ConfigManager::ResetToDefaults(
    const identity::DeviceIdentity &deviceIdentity) {
  ApplyDefaults(deviceIdentity);
  return Save(settings_);
}

const ReceiverSettings &ConfigManager::settings() const { return settings_; }

bool ConfigManager::Save(const ReceiverSettings &candidate) {
  settings_ = candidate;
  Validate(settings_);

  StoredReceiverSettings blob{};
  blob.magic = kSettingsMagic;
  blob.version = kSettingsVersion;
  blob.payloadSize = sizeof(ReceiverSettings);
  blob.payload = settings_;
  blob.crc32 = ComputeCrc(blob.payload);
  return nvsStore_.WriteBytes(storage::keys::kConfigNamespace,
                              storage::keys::kSettingsBlob, &blob, sizeof(blob));
}

void ConfigManager::ApplyDefaults(const identity::DeviceIdentity &deviceIdentity) {
  std::memset(&settings_, 0, sizeof(settings_));
  std::strncpy(settings_.deviceDisplayName, deviceIdentity.deviceId,
               sizeof(settings_.deviceDisplayName) - 1);
  std::strncpy(settings_.otaChannel, "stable", sizeof(settings_.otaChannel) - 1);
  settings_.bleProvisioningEnabled = 1;
  settings_.espNowBroadcast = 1;
  settings_.mqttPort = 1883;
}

void ConfigManager::Validate(ReceiverSettings &candidate) const {
  candidate.deviceDisplayName[sizeof(candidate.deviceDisplayName) - 1] = '\0';
  candidate.tenantId[sizeof(candidate.tenantId) - 1] = '\0';
  candidate.siteId[sizeof(candidate.siteId) - 1] = '\0';
  candidate.wardId[sizeof(candidate.wardId) - 1] = '\0';
  candidate.roomId[sizeof(candidate.roomId) - 1] = '\0';
  candidate.wifiSsid[sizeof(candidate.wifiSsid) - 1] = '\0';
  candidate.wifiPassword[sizeof(candidate.wifiPassword) - 1] = '\0';
  candidate.mqttHost[sizeof(candidate.mqttHost) - 1] = '\0';
  candidate.mqttUsername[sizeof(candidate.mqttUsername) - 1] = '\0';
  candidate.mqttPassword[sizeof(candidate.mqttPassword) - 1] = '\0';
  candidate.espNowPeerMac[sizeof(candidate.espNowPeerMac) - 1] = '\0';
  candidate.otaUrl[sizeof(candidate.otaUrl) - 1] = '\0';
  candidate.otaChannel[sizeof(candidate.otaChannel) - 1] = '\0';
  candidate.mqttEnabled = candidate.mqttEnabled ? 1 : 0;
  candidate.espNowEnabled = candidate.espNowEnabled ? 1 : 0;
  candidate.espNowBroadcast = candidate.espNowBroadcast ? 1 : 0;
  candidate.bleProvisioningEnabled = candidate.bleProvisioningEnabled ? 1 : 0;
  if (candidate.mqttPort == 0) {
    candidate.mqttPort = 1883;
  }
  if (candidate.espNowChannel > 14) {
    candidate.espNowChannel = 0;
  }
  if (candidate.otaChannel[0] == '\0') {
    std::strncpy(candidate.otaChannel, "stable",
                 sizeof(candidate.otaChannel) - 1);
  }
}

uint32_t ConfigManager::ComputeCrc(const ReceiverSettings &payload) const {
  uint32_t crc = 0xFFFFFFFFUL;
  const auto *bytes = reinterpret_cast<const uint8_t *>(&payload);
  for (size_t index = 0; index < sizeof(ReceiverSettings); ++index) {
    crc ^= bytes[index];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 1U) ? (crc >> 1U) ^ 0xEDB88320UL : (crc >> 1U);
    }
  }
  return ~crc;
}

}  // namespace config
