#pragma once

#include "identity/DeviceIdentity.h"

namespace connectivity {

class MdnsManager {
 public:
  bool Begin(const char *hostName, const identity::DeviceIdentity &deviceIdentity,
             const char *pid);
  void Tick(bool networkReady);

 private:
  const char *hostName_ = nullptr;
  const identity::DeviceIdentity *deviceIdentity_ = nullptr;
  const char *pid_ = nullptr;
  bool started_ = false;
};

}  // namespace connectivity
