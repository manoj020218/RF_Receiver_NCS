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
#include "nurse/NurseSettings.h"
#include "nurse/RelayService.h"
#include "nurse/TimeService.h"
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
  /* Close a call (hold, app, web page or MQTT). Publishes the event, stops the relay
   * when nothing is left open. */
  calls::CallEvent AttendCall(const char *callId, calls::AttendMethod method,
                              const char *attendedBy, uint32_t nowMs);

 private:
  /* One press = frames from the same remote with no gap longer than gapMs. A new
   * press on a bed without a call opens one at once. On a bed that already has a
   * call, the press is held back until release: held >= holdAttendSeconds attends
   * the call, shorter counts as a repeat. */
  struct PressSession {
    bool active = false;
    uint8_t slot = 0;
    uint32_t startMs = 0;
    uint32_t lastMs = 0;
    uint32_t gapMs = 0;
    bool callExisted = false;
    bool attended = false;
    char callId[24]{};
  };

  void HandleReceiverEvent(const rf::ReceiverEvent &event, uint32_t nowMs);
  void HandleMappedPress(const remotes::RemoteRecord &remote, uint32_t gapMs,
                         uint32_t nowMs);
  void CancelCallsFor(const remotes::RemoteRecord &remote, uint32_t nowMs);
  void CheckHold(uint32_t nowMs);
  void FinishPress(uint32_t nowMs);
  void TickNurse(uint32_t nowMs);
  void TickResetButton(uint32_t nowMs);
  void PublishCallEvent(events::SystemEventType type,
                        const calls::ActiveCallRecord &call, const char *message,
                        uint32_t nowMs);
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
  nurse::NurseSettingsStore nurseSettings_{};
  nurse::TimeService time_{};
  nurse::RelayService relay_{};
  PressSession press_{};
  uint32_t lastOverdueCheckMs_ = 0;
  uint32_t confirmBlinkUntilMs_ = 0;   // external LED blinks fast: call attended by hold
  uint32_t lastStatePublishMs_ = 0;
  uint32_t lastHealthPublishMs_ = 0;
  uint32_t statusLedPulseUntilMs_ = 0;
  uint32_t externalSignalLedPulseUntilMs_ = 0;
  uint32_t restartAtMs_ = 0;
  char otaCorrelationId_[64]{};
  char otaRequestedVersion_[32]{};
  bool statusLedInitialized_ = false;
  bool externalSignalLedInitialized_ = false;
  // Factory-reset button: armed only after it has been seen released once (a stuck or
  // shorted button at power-up never erases anything).
  bool resetArmed_ = false;
  uint32_t resetPressedMs_ = 0;
  // Reset button feedback on the LEDs: 0 none, 1 slow blink (keep holding), 2 very fast (done, let go).
  uint8_t resetLedMode_ = 0;
  uint32_t resetAcceptedMs_ = 0;
  void DriveResetLeds(uint32_t nowMs);
  bool onlineEventPending_ = true;
};

}  // namespace app
