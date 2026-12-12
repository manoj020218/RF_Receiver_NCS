#pragma once

#include "config/ConfigTypes.h"
#include "identity/DeviceIdentity.h"
#include "storage/NvsStore.h"

namespace config {

class ConfigManager {
 public:
  bool Begin(const identity::DeviceIdentity &deviceIdentity);
  bool ResetToDefaults(const identity::DeviceIdentity &deviceIdentity);
  const ReceiverSettings &settings() const;
  bool Save(const ReceiverSettings &candidate);

 private:
  void ApplyDefaults(const identity::DeviceIdentity &deviceIdentity);
  void Validate(ReceiverSettings &candidate) const;
  uint32_t ComputeCrc(const ReceiverSettings &payload) const;

  storage::NvsStore nvsStore_{};
  ReceiverSettings settings_{};
};

}  // namespace config
