#include "connectivity/MdnsManager.h"

#include <ESPmDNS.h>

namespace connectivity {

bool MdnsManager::Begin(const char *hostName,
                        const identity::DeviceIdentity &deviceIdentity,
                        const char *pid) {
  hostName_ = hostName;
  deviceIdentity_ = &deviceIdentity;
  pid_ = pid;
  return hostName_ != nullptr && hostName_[0] != '\0' &&
         deviceIdentity_ != nullptr;
}

void MdnsManager::Tick(bool networkReady) {
  if (!networkReady || started_ || hostName_ == nullptr) {
    return;
  }

  started_ = MDNS.begin(hostName_);
  if (!started_ || deviceIdentity_ == nullptr) {
    return;
  }

  MDNS.addService("http", "tcp", 80);
  MDNS.addServiceTxt("http", "tcp", "pid", pid_ == nullptr ? "" : pid_);
  MDNS.addServiceTxt("http", "tcp", "deviceId", deviceIdentity_->deviceId);
  MDNS.addServiceTxt("http", "tcp", "ble", "wifi_only");
  MDNS.addServiceTxt("http", "tcp", "provision", "lan_http");
  MDNS.addServiceTxt("http", "tcp", "path", "/api/v1/provisioning/info");

  MDNS.addService("jnx-rfnc", "tcp", 80);
  MDNS.addServiceTxt("jnx-rfnc", "tcp", "pid", pid_ == nullptr ? "" : pid_);
  MDNS.addServiceTxt("jnx-rfnc", "tcp", "deviceId", deviceIdentity_->deviceId);
  MDNS.addServiceTxt("jnx-rfnc", "tcp", "ble", "wifi_only");
  MDNS.addServiceTxt("jnx-rfnc", "tcp", "provision", "lan_http");
  MDNS.addServiceTxt("jnx-rfnc", "tcp", "path", "/api/v1/provisioning/info");
}

}  // namespace connectivity
