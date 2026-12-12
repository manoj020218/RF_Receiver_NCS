#pragma once

#include "config/ConfigTypes.h"
#include "identity/DeviceIdentity.h"

namespace connectivity {

class WifiManager {
 public:
  bool Begin(const identity::DeviceIdentity &deviceIdentity,
             const config::ReceiverSettings &settings);
  void Tick();
  void ApplySettings(const config::ReceiverSettings &settings);
  bool IsAccessPointMode() const;
  bool IsStationConnected() const;
  const char *HostName() const;
  const char *AccessPointSsid() const;
  const char *StationSsid() const;
  const char *AccessPointPassword() const;

 private:
  void StartAccessPoint();
  void StartStation();

  char hostName_[24]{};
  char accessPointSsid_[24]{};
  char accessPointPassword_[20]{};
  char stationSsid_[33]{};
  char stationPassword_[65]{};
  uint32_t lastStationAttemptMs_ = 0;
  bool accessPointMode_ = false;
};

}  // namespace connectivity
