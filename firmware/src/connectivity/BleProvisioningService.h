#pragma once

#include "config/ConfigManager.h"
#include "identity/DeviceIdentity.h"
#include "connectivity/WifiManager.h"

namespace connectivity {

class BleProvisioningService {
 public:
  bool Begin(const identity::DeviceIdentity &deviceIdentity,
             config::ConfigManager &configManager, WifiManager &wifiManager);
  void Tick();
  bool IsActive() const;
  bool ApplyJson(const char *payload);

 private:
  void TickNetworkScan();
  void TickLifecycle(uint32_t nowMs);
  bool Start();
  void Stop();
};

}  // namespace connectivity
