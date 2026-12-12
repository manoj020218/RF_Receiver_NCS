#pragma once

#include "storage/LittleFsStore.h"
#include "storage/NvsStore.h"
#include "esp_err.h"
#include "identity/DeviceIdentity.h"

namespace app {

class BootManager {
 public:
  esp_err_t Initialize();
  const identity::DeviceIdentity &device_identity() const;

 private:
  esp_err_t InitializeNvs();
  esp_err_t InitializeStorage();
  void LogStartupSummary() const;

  identity::DeviceIdentity deviceIdentity_{};
  storage::NvsStore nvsStore_{};
  storage::LittleFsStore littleFsStore_{};
  uint32_t storageSchemaVersion_ = 0;
};

}  // namespace app
