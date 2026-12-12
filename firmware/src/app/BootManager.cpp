#include "app/BootManager.h"

#include <inttypes.h>

#include "board/BoardConfig.h"
#include "config/Defaults.h"
#include "esp_log.h"
#include "identity/ProductIdentity.h"
#include "nvs_flash.h"
#include "storage/StorageMigrator.h"

namespace app {

namespace {

constexpr char kTag[] = "BootManager";

}  // namespace

esp_err_t BootManager::Initialize() {
  esp_err_t err = InitializeNvs();
  if (err != ESP_OK) {
    return err;
  }

  err = InitializeStorage();
  if (err != ESP_OK) {
    return err;
  }

  err = identity::LoadDeviceIdentity(deviceIdentity_);
  if (err != ESP_OK) {
    return err;
  }

  LogStartupSummary();
  return ESP_OK;
}

const identity::DeviceIdentity &BootManager::device_identity() const {
  return deviceIdentity_;
}

esp_err_t BootManager::InitializeNvs() {
  esp_err_t err = nvs_flash_init();
  if (err == ESP_ERR_NVS_NO_FREE_PAGES ||
      err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
    ESP_LOGW(kTag, "NVS init returned %s, erasing and retrying",
             esp_err_to_name(err));
    const esp_err_t eraseErr = nvs_flash_erase();
    if (eraseErr != ESP_OK) {
      ESP_LOGE(kTag, "NVS erase failed: %s", esp_err_to_name(eraseErr));
      return eraseErr;
    }
    err = nvs_flash_init();
  }
  return err;
}

esp_err_t BootManager::InitializeStorage() {
  if (!littleFsStore_.Begin(config::kLittleFsFormatOnFail)) {
    ESP_LOGE(kTag, "LittleFS mount failed");
    return ESP_FAIL;
  }

  storage::StorageMigrator migrator{nvsStore_};
  auto result = migrator.EnsureSchema(config::kStorageSchemaVersion);
  if (!result.success) {
    ESP_LOGW(kTag, "Storage schema bootstrap failed, resetting NVS");
    nvs_flash_deinit();
    esp_err_t err = nvs_flash_erase();
    if (err != ESP_OK) {
      ESP_LOGE(kTag, "NVS erase failed during storage recovery: %s",
               esp_err_to_name(err));
      return err;
    }

    err = nvs_flash_init();
    if (err != ESP_OK) {
      ESP_LOGE(kTag, "NVS re-init failed during storage recovery: %s",
               esp_err_to_name(err));
      return err;
    }

    result = migrator.EnsureSchema(config::kStorageSchemaVersion);
    if (!result.success) {
      ESP_LOGE(kTag, "Storage schema bootstrap failed after NVS reset");
      return ESP_FAIL;
    }
  }

  storageSchemaVersion_ = result.storedVersion;
  return ESP_OK;
}

void BootManager::LogStartupSummary() const {
  const auto &product = identity::GetProductIdentity();

  ESP_LOGI(kTag, "Booting %s", product.productName);
  ESP_LOGI(kTag, "PID=%s profile=%s hw=%s fw=%s", product.pid,
           product.firmwareProfile, product.hardwareRevision,
           product.firmwareVersion);
  ESP_LOGI(kTag, "Build=%s manufacturer=%s", deviceIdentity_.buildDate,
           product.manufacturer);
  ESP_LOGI(kTag, "Board=%s data=%d cs=%d led=%d extLed=%d",
           board::kBoardProfile.boardName,
           board::kBoardProfile.pins.rfDataGpio,
           board::kBoardProfile.pins.rfCsGpio,
           board::kBoardProfile.pins.statusLedGpio,
           board::kBoardProfile.pins.externalSignalLedGpio);
  ESP_LOGI(kTag, "Storage schema=%" PRIu32 " littlefs=%s", storageSchemaVersion_,
           littleFsStore_.Exists("/index.html") ? "mounted" : "mounted-no-ui");
  ESP_LOGI(kTag, "Chip=%s rev=%u flash=%" PRIu32 " bytes",
           deviceIdentity_.chipModel, deviceIdentity_.chipRevision,
           deviceIdentity_.flashSize);
  ESP_LOGI(kTag, "Device=%s mac=%s ap=%s mdns=%s.local",
           deviceIdentity_.deviceId, deviceIdentity_.macAddress,
           deviceIdentity_.accessPointSsid, deviceIdentity_.mdnsHost);
}

}  // namespace app
