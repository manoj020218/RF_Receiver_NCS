#pragma once

#include <cstdint>

#include "app/BootManager.h"
#include "calls/CallManager.h"
#include "config/ConfigManager.h"
#include "connectivity/BleProvisioningService.h"
#include "connectivity/EspNowService.h"
#include "connectivity/MdnsManager.h"
#include "connectivity/WifiManager.h"
#include "esp_err.h"
#include "events/SystemEvent.h"
#include "mqtt/MqttService.h"
#include "ota/OtaManager.h"
#include "remotes/RemoteService.h"
#include "rf/RfReceiver.h"
#include "web/WebServerService.h"

namespace app {

class AppController {
 public:
  AppController();
  esp_err_t Start();
  void Tick();

 private:
  void HandleReceiverEvent(const rf::ReceiverEvent &event, uint32_t nowMs);
  void HandleMqttCommand(const mqtt::PendingCommand &command, uint32_t nowMs);
  void HandleOtaState(uint32_t nowMs);
  void PublishSystemEvent(const events::SystemEvent &event);
  void PublishHealthIfDue(uint32_t nowMs);
  void PublishStateIfDue(uint32_t nowMs);
  void ScheduleRestart(uint32_t nowMs, uint32_t delayMs);
  void InitializeStatusLed();
  void InitializeExternalSignalLed();
  void UpdateStatusLed(uint32_t nowMs);
  void UpdateExternalSignalLed(uint32_t nowMs);
  void PulseStatusLed(uint32_t nowMs);
  void PulseExternalSignalLed(uint32_t nowMs);

  BootManager bootManager_{};
  rf::RfReceiver rfReceiver_{}; 
  remotes::RemoteService remoteService_{};
  calls::CallManager callManager_{};
  config::ConfigManager configManager_{};
  connectivity::WifiManager wifiManager_{};
  connectivity::MdnsManager mdnsManager_{};
  connectivity::BleProvisioningService bleProvisioning_{};
  connectivity::EspNowService espNowService_{};
  mqtt::MqttService mqttService_{};
  ota::OtaManager otaManager_{};
  web::WebServerService webServer_;
  uint32_t lastStatePublishMs_ = 0;
  uint32_t lastHealthPublishMs_ = 0;
  uint32_t statusLedPulseUntilMs_ = 0;
  uint32_t externalSignalLedPulseUntilMs_ = 0;
  uint32_t restartAtMs_ = 0;
  char otaCorrelationId_[64]{};
  char otaRequestedVersion_[32]{};
  bool statusLedInitialized_ = false;
  bool externalSignalLedInitialized_ = false;
  bool onlineEventPending_ = true;
};

}  // namespace app
