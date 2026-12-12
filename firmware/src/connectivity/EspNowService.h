#pragma once

#include "config/ConfigTypes.h"
#include "connectivity/EspNowPacket.h"
#include "events/SystemEvent.h"
#include "identity/DeviceIdentity.h"

namespace connectivity {

struct EspNowStats {
  bool ready = false;
  bool enabled = false;
  bool peerConfigured = false;
  uint32_t sentCount = 0;
  uint32_t failCount = 0;
  char peerMac[18]{};
  char lastStatus[24]{};
};

class EspNowService {
 public:
  bool Begin(const identity::DeviceIdentity &deviceIdentity,
             const config::ReceiverSettings &settings);
  void ApplySettings(const config::ReceiverSettings &settings);
  bool PublishSystemEvent(const events::SystemEvent &event);
  bool IsReady() const;
  const EspNowStats &stats() const;
  void NoteSendResult(bool success);

 private:
  bool SyncPeer(const uint8_t *address, bool shouldExist, uint8_t channel);
  bool ParseMac(const char *text, uint8_t output[6]) const;

  char deviceId_[24]{};
  uint8_t peerMac_[6]{};
  uint32_t nextSequence_ = 1;
  bool initialized_ = false;
  bool broadcastEnabled_ = false;
  EspNowStats stats_{};
};

}  // namespace connectivity
