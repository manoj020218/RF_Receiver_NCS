#pragma once

#include <cstdint>

#include "esp_err.h"

namespace identity {

struct DeviceIdentity {
  char buildDate[32];
  char chipModel[16];
  uint16_t chipRevision;
  uint32_t flashSize;
  char deviceId[24];
  char macAddress[18];
  char accessPointSsid[24];
  char bleProvisioningName[24];
  char mdnsHost[24];
};

esp_err_t LoadDeviceIdentity(DeviceIdentity &out);

}  // namespace identity

