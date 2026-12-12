#include "identity/DeviceIdentity.h"

#include <cstdio>

#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_mac.h"
#include "identity/IdentityFormatter.h"
#include "identity/ProductIdentity.h"

namespace identity {

namespace {

constexpr char kChipModel[] = "ESP32-C3";

}  // namespace

esp_err_t LoadDeviceIdentity(DeviceIdentity &out) {
  uint8_t mac[6] = {};
  esp_err_t err = esp_read_mac(mac, ESP_MAC_WIFI_STA);
  if (err != ESP_OK) {
    return err;
  }

  esp_chip_info_t chipInfo{};
  esp_chip_info(&chipInfo);

  uint32_t flashSize = 0;
  err = esp_flash_get_size(nullptr, &flashSize);
  if (err != ESP_OK) {
    return err;
  }

  const auto &product = GetProductIdentity();
  SafeWrite(out.buildDate, sizeof(out.buildDate), __DATE__ " " __TIME__);
  SafeWrite(out.chipModel, sizeof(out.chipModel), kChipModel);
  out.chipRevision = static_cast<uint16_t>(chipInfo.revision);
  out.flashSize = flashSize;

  FormatDeviceId(product.defaultDevicePrefix, mac, out.deviceId,
                 sizeof(out.deviceId));
  FormatMacAddress(mac, out.macAddress, sizeof(out.macAddress));
  FormatDeviceId(product.defaultDevicePrefix, mac, out.accessPointSsid,
                 sizeof(out.accessPointSsid));
  FormatDeviceId(product.defaultDevicePrefix, mac, out.bleProvisioningName,
                 sizeof(out.bleProvisioningName));
  FormatLowerHostname(product.defaultDevicePrefix, mac, out.mdnsHost,
                      sizeof(out.mdnsHost));

  return ESP_OK;
}

}  // namespace identity

