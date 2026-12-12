#pragma once

#include <ArduinoJson.h>

#include "calls/CallManager.h"
#include "config/ConfigManager.h"
#include "connectivity/BleProvisioningService.h"
#include "connectivity/EspNowService.h"
#include "connectivity/WifiManager.h"
#include "events/SystemEvent.h"
#include "identity/DeviceIdentity.h"
#include "mqtt/MqttService.h"
#include "ota/OtaManager.h"
#include "remotes/RemoteService.h"
#include "remotes/RemoteTypes.h"
#include "rf/RfTypes.h"

namespace web {

class WebServerService {
 public:
  WebServerService(const identity::DeviceIdentity &deviceIdentity,
                   config::ConfigManager &configManager,
                   connectivity::WifiManager &wifiManager,
                   remotes::RemoteService &remoteService,
                   calls::CallManager &callManager,
                   mqtt::MqttService &mqttService, ota::OtaManager &otaManager,
                   connectivity::BleProvisioningService &bleProvisioning,
                   connectivity::EspNowService &espNowService);
  bool Begin();
  void Tick();
  void RecordRfObservation(const rf::ReceiverEvent &receiverEvent,
                           const remotes::RemoteEvent *remoteEvent,
                           uint32_t nowMs);
  void PublishTelemetryTopics(const config::ReceiverSettings &settings);

 private:
  struct RfObservation {
    bool valid = false;
    rf::ReceiverEvent receiverEvent{};
    remotes::RemoteEvent remoteEvent{};
    uint32_t observedAtMs = 0;
  };

  bool ApplyConfigPatch(JsonVariantConst request, bool preserveSecrets);
  void FillConfigDocument(JsonDocument &document) const;
  void BuildDeviceDocument(JsonDocument &document) const;
  void BuildStatusDocument(JsonDocument &document) const;
  void BuildLastRfDocument(JsonDocument &document) const;
  void BuildProvisioningDocument(JsonDocument &document) const;
  void BuildRemotesDocument(JsonDocument &document) const;
  void BuildCallsDocument(JsonDocument &document) const;
  void BuildCallHistoryDocument(JsonDocument &document) const;
  void HandleIndex();
  void HandleDevice();
  void HandleStatus();
  void HandleLastRf();
  void HandleRfProfiles();
  void HandleRfProfileSave();
  void HandleConfig();
  void HandleRemotes();
  void HandleCalls();
  void HandleCallHistory();
  void HandleLearnStart();
  void HandleLearnFreeze();
  void HandleRemoteSave();
  void HandleCallAttend();
  void HandleOtaStatus();
  void HandleOtaCloud();
  void HandleProvisioningInfo();
  void HandleNetworkUpdate();
  void HandleUpdateDone();
  void HandleUpdateUpload();
  void PublishSystemEvent(const events::SystemEvent &event);

  const identity::DeviceIdentity &deviceIdentity_;
  config::ConfigManager &configManager_;
  connectivity::WifiManager &wifiManager_;
  remotes::RemoteService &remoteService_;
  calls::CallManager &callManager_;
  mqtt::MqttService &mqttService_;
  ota::OtaManager &otaManager_;
  connectivity::BleProvisioningService &bleProvisioning_;
  connectivity::EspNowService &espNowService_;
  RfObservation lastRfObservation_{};
};

}  // namespace web
