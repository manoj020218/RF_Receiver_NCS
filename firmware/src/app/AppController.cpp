#include "app/AppController.h"

#include <Arduino.h>

#include "board/BoardConfig.h"
#include "config/TestBuildConfig.h"
#include "esp_log.h"
#include "identity/ProductIdentity.h"

namespace app {

namespace {

constexpr char kTag[] = "AppController";
constexpr uint32_t kStatusLedPulseMs = 180;
constexpr uint32_t kExternalSignalLedPulseMs = 220;

}  // namespace

AppController::AppController()
    : webServer_(bootManager_.device_identity(), configManager_, wifiManager_,
                 remoteService_, callManager_, mqttService_, otaManager_,
                 bleProvisioning_, espNowService_) {}

esp_err_t AppController::Start() {
  relay_.Begin(board::kBoardProfile.pins.relayGpio, board::kRelayActiveLow);   // first: relay off as early as possible
  InitializeStatusLed();
  InitializeExternalSignalLed();

  if (bootManager_.Initialize() != ESP_OK ||
      !configManager_.Begin(bootManager_.device_identity()) ||
      !rfReceiver_.Begin(board::kBoardProfile.pins) || !remoteService_.Begin() ||
      !callManager_.Begin()) {
    ESP_LOGE(kTag, "Core startup failed");
    return ESP_FAIL;
  }

  nurseSettings_.Begin();
  time_.Begin();
  webServer_.AttachNurse(
      &nurseSettings_, &time_, &relay_,
      [this](const char *callId, calls::AttendMethod method, const char *by) {
        return AttendCall(callId, method, by, millis()).type ==
               calls::CallEventType::kAttended;
      });

  otaManager_.Begin(identity::GetProductIdentity().firmwareVersion);
  otaManager_.MarkAppValid();
  mqttService_.Begin(bootManager_.device_identity(),
                     identity::GetProductIdentity().pid);

  if (!wifiManager_.Begin(bootManager_.device_identity(),
                          configManager_.settings()) ||
      !mdnsManager_.Begin(wifiManager_.HostName(),
                          bootManager_.device_identity(),
                          identity::GetProductIdentity().pid) ||
      !webServer_.Begin()) {
    ESP_LOGE(kTag, "Connectivity startup failed");
    return ESP_FAIL;
  }

  if (config::kEnableBleProvisioning &&
      configManager_.settings().bleProvisioningEnabled &&
      !bleProvisioning_.Begin(bootManager_.device_identity(), configManager_,
                              wifiManager_)) {
    ESP_LOGW(kTag, "BLE provisioning unavailable");
  }
  if (config::kEnableEspNowTransport &&
      !espNowService_.Begin(bootManager_.device_identity(),
                            configManager_.settings())) {
    ESP_LOGW(kTag, "ESP-NOW transport unavailable");
  }

  return ESP_OK;
}

void AppController::Tick() {
  const uint32_t nowMs = millis();
  UpdateStatusLed(nowMs);
  UpdateExternalSignalLed(nowMs);
  espNowService_.ApplySettings(configManager_.settings());
  wifiManager_.Tick();
  mdnsManager_.Tick(wifiManager_.IsStationConnected() ||
                    wifiManager_.IsAccessPointMode());
  bleProvisioning_.Tick();
  // RAM: the cloud TLS session and Bluetooth do not fit together (the web server then stops
  // accepting connections). Bluetooth is only on for setup (first minute on Wi-Fi), so the
  // cloud connection waits until it is off.
  mqttService_.Tick(nowMs, configManager_.settings(),
                    wifiManager_.IsStationConnected() && !bleProvisioning_.IsActive());
  otaManager_.Tick(nowMs);
  webServer_.Tick();
  PublishStateIfDue(nowMs);
  PublishHealthIfDue(nowMs);

  const auto learningEvent = remoteService_.Tick(nowMs);
  if (learningEvent.type == remotes::RemoteEventType::kLearningTimeout) {
    mqttService_.PublishEvent(configManager_.settings(), "learning_timeout",
                              "RF learning window expired", nullptr);
  }

  for (uint8_t processed = 0; processed < 4; ++processed) {
    const auto receiverEvent = rfReceiver_.Poll();
    if (receiverEvent.type == rf::ReceiverEventType::kNone) {
      break;
    }
    HandleReceiverEvent(receiverEvent, nowMs);
  }
  mqtt::PendingCommand command{};
  if (mqttService_.PopCommand(command)) {
    HandleMqttCommand(command, nowMs);
  }

  TickNurse(nowMs);
  TickResetButton(nowMs);

  HandleOtaState(nowMs);
  if (restartAtMs_ != 0 &&
      static_cast<int32_t>(nowMs - restartAtMs_) >= 0) {
    otaManager_.ClearRebootFlag();
    ESP.restart();
  }
}

void AppController::PublishSystemEvent(const events::SystemEvent &event) {
  mqttService_.PublishSystemEvent(configManager_.settings(), event);
  webServer_.PublishTelemetryTopics(configManager_.settings());
  espNowService_.PublishSystemEvent(event);
}

void AppController::PublishHealthIfDue(uint32_t nowMs) {
  if (onlineEventPending_) {
    events::SystemEvent online{};
    online.type = events::SystemEventType::kDeviceOnline;
    online.uptimeMs = nowMs;
    std::snprintf(online.message, sizeof(online.message), "%s", "Device online");
    PublishSystemEvent(online);
    onlineEventPending_ = false;
  }
  if (nowMs - lastHealthPublishMs_ < 60000) return;

  events::SystemEvent health{};
  health.type = events::SystemEventType::kDeviceHealth;
  health.uptimeMs = nowMs;
  health.pairedRemotes = static_cast<uint16_t>(remoteService_.repository().Count());
  health.activeCalls = static_cast<uint16_t>(callManager_.ActiveCount());
  health.wifiConnected = wifiManager_.IsStationConnected() ? 1U : 0U;
  health.mqttConnected = mqttService_.IsConnected() ? 1U : 0U;
  std::snprintf(health.message, sizeof(health.message), "%s", "Periodic health");
  PublishSystemEvent(health);
  lastHealthPublishMs_ = nowMs;
}

void AppController::PublishStateIfDue(uint32_t nowMs) {
  if (nowMs - lastStatePublishMs_ < 30000) {
    return;
  }
  lastStatePublishMs_ = nowMs;
  mqttService_.PublishState(configManager_.settings(),
                            remoteService_.repository().Count(),
                            callManager_.ActiveCount(),
                            wifiManager_.IsAccessPointMode());
  webServer_.PublishTelemetryTopics(configManager_.settings());
}

void AppController::ScheduleRestart(uint32_t nowMs, uint32_t delayMs) {
  if (restartAtMs_ == 0) {
    restartAtMs_ = nowMs + delayMs;
  }
}

void AppController::InitializeStatusLed() {
  if (board::kBoardProfile.pins.statusLedGpio == board::kUnusedGpio) {
    return;
  }

  pinMode(static_cast<int>(board::kBoardProfile.pins.statusLedGpio), OUTPUT);
  digitalWrite(static_cast<int>(board::kBoardProfile.pins.statusLedGpio), HIGH);
  statusLedInitialized_ = true;
}

void AppController::InitializeExternalSignalLed() {
  if (board::kBoardProfile.pins.externalSignalLedGpio == board::kUnusedGpio) {
    return;
  }

  pinMode(static_cast<int>(board::kBoardProfile.pins.externalSignalLedGpio),
          OUTPUT);
  digitalWrite(static_cast<int>(board::kBoardProfile.pins.externalSignalLedGpio),
               LOW);
  externalSignalLedInitialized_ = true;
}

// Steady state on both LEDs (onboard GPIO8 and external GPIO5) when nothing else is shown:
// not set up (factory default, no Wi-Fi saved) = continuous fast blink;
// Wi-Fi saved but not connected = slow blink; normal = off.
bool AppController::IdleLedLit(uint32_t nowMs) const {
  if (configManager_.settings().wifiSsid[0] == 0) return ((nowMs / 150) % 2) == 0;
  if (!wifiManager_.IsStationConnected()) return ((nowMs / 500) % 2) == 0;
  return false;
}

void AppController::UpdateStatusLed(uint32_t nowMs) {
  if (!statusLedInitialized_ || resetLedMode_ != 0) {
    return;   // the reset button drives the LEDs while it is held
  }

  const bool pulseActive =
      statusLedPulseUntilMs_ != 0 &&
      static_cast<int32_t>(statusLedPulseUntilMs_ - nowMs) > 0;
  // Attended by hold: the onboard LED blinks fast too (0.2.2), so the nurse gets
  // the "let go" signal even when no external LED is wired. Active low.
  const bool confirming =
      confirmBlinkUntilMs_ != 0 &&
      static_cast<int32_t>(confirmBlinkUntilMs_ - nowMs) > 0;
  const bool lit = confirming ? ((nowMs / 100) % 2) == 0 : (pulseActive || IdleLedLit(nowMs));
  digitalWrite(static_cast<int>(board::kBoardProfile.pins.statusLedGpio),
               lit ? LOW : HIGH);
  if (!pulseActive) {
    statusLedPulseUntilMs_ = 0;
  }
}

void AppController::UpdateExternalSignalLed(uint32_t nowMs) {
  if (!externalSignalLedInitialized_ || resetLedMode_ != 0) {
    return;
  }

  const bool pulseActive =
      externalSignalLedPulseUntilMs_ != 0 &&
      static_cast<int32_t>(externalSignalLedPulseUntilMs_ - nowMs) > 0;
  const bool confirming =
      confirmBlinkUntilMs_ != 0 &&
      static_cast<int32_t>(confirmBlinkUntilMs_ - nowMs) > 0;
  if (!confirming) confirmBlinkUntilMs_ = 0;
  // Attended by hold: fast blink for 2 s so the nurse knows she can let go.
  const bool level = confirming ? ((nowMs / 100) % 2) == 0 : (pulseActive || IdleLedLit(nowMs));
  digitalWrite(static_cast<int>(board::kBoardProfile.pins.externalSignalLedGpio),
               level ? HIGH : LOW);
  if (!pulseActive) {
    externalSignalLedPulseUntilMs_ = 0;
  }
}

void AppController::PulseStatusLed(uint32_t nowMs) {
  if (!statusLedInitialized_) {
    return;
  }

  statusLedPulseUntilMs_ = nowMs + kStatusLedPulseMs;
  digitalWrite(static_cast<int>(board::kBoardProfile.pins.statusLedGpio), LOW);
}

void AppController::PulseExternalSignalLed(uint32_t nowMs) {
  if (!externalSignalLedInitialized_) {
    return;
  }

  externalSignalLedPulseUntilMs_ = nowMs + kExternalSignalLedPulseMs;
  digitalWrite(static_cast<int>(board::kBoardProfile.pins.externalSignalLedGpio),
               HIGH);
}

}  // namespace app
