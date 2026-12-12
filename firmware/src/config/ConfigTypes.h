#pragma once

#include <cstdint>

namespace config {

struct ReceiverSettings {
  char deviceDisplayName[32]{};
  char tenantId[32]{};
  char siteId[16]{};
  char wardId[16]{};
  char roomId[16]{};
  char wifiSsid[33]{};
  char wifiPassword[65]{};
  uint8_t mqttEnabled = 0;
  char mqttHost[65]{};
  uint16_t mqttPort = 1883;
  char mqttUsername[33]{};
  char mqttPassword[65]{};
  uint8_t espNowEnabled = 0;
  uint8_t espNowBroadcast = 1;
  uint8_t espNowChannel = 0;
  char espNowPeerMac[18]{};
  char otaUrl[192]{};
  char otaChannel[24]{};
  uint8_t bleProvisioningEnabled = 1;
};

struct StoredReceiverSettings {
  uint32_t magic = 0;
  uint16_t version = 0;
  uint16_t payloadSize = 0;
  ReceiverSettings payload{};
  uint32_t crc32 = 0;
};

}  // namespace config
