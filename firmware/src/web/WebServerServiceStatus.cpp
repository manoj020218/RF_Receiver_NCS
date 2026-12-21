#include "web/WebServerService.h"

#include <Arduino.h>
#include <esp_system.h>
#include <cinttypes>
#include <cstdio>

#include "board/BoardConfig.h"
#include "config/TestBuildConfig.h"
#include "soc/gpio_reg.h"
#include "identity/ProductIdentity.h"
#include "web/WebServerShared.h"

namespace web {

namespace {

const char *CallStatusName(calls::CallStatus status) {
  switch (status) {
    case calls::CallStatus::kActiveUnattended:
      return "active_unattended";
    case calls::CallStatus::kAttended:
      return "attended";
    case calls::CallStatus::kCleared:
      return "cleared";
    case calls::CallStatus::kRecoveredAfterReboot:
      return "recovered_after_reboot";
    default:
      return "idle";
  }
}

const char *RfStateName(remotes::RemoteEventType type) {
  switch (type) {
    case remotes::RemoteEventType::kMappedRemote:
      return "mapped_remote";
    case remotes::RemoteEventType::kUnknownRemote:
      return "unknown_remote";
    case remotes::RemoteEventType::kLearningCandidate:
      return "learning_candidate";
    case remotes::RemoteEventType::kLearningDuplicate:
      return "learning_duplicate";
    case remotes::RemoteEventType::kLearningConflict:
      return "learning_conflict";
    case remotes::RemoteEventType::kLearningTimeout:
      return "learning_timeout";
    case remotes::RemoteEventType::kLearningSaved:
      return "learning_saved";
    case remotes::RemoteEventType::kLearningCapacityFull:
      return "learning_capacity_full";
    default:
      return "none";
  }
}

const char *RfStateMessage(remotes::RemoteEventType type) {
  switch (type) {
    case remotes::RemoteEventType::kMappedRemote:
      return "Known remote signal received";
    case remotes::RemoteEventType::kUnknownRemote:
      return "RF signal received, remote is not learned";
    case remotes::RemoteEventType::kLearningCandidate:
      return "RF signal received during learn window";
    case remotes::RemoteEventType::kLearningDuplicate:
      return "RF signal matches an already learned remote";
    case remotes::RemoteEventType::kLearningConflict:
      return "Learning conflict, multiple different RF codes received";
    case remotes::RemoteEventType::kLearningTimeout:
      return "Learning window expired";
    case remotes::RemoteEventType::kLearningSaved:
      return "Learned remote saved";
    case remotes::RemoteEventType::kLearningCapacityFull:
      return "Remote storage is full";
    default:
      return "No RF signal captured yet";
  }
}

const char *ReceiverStateName(remotes::RemoteEventType remoteType,
                              rf::ReceiverEventType receiverType) {
  if (remoteType != remotes::RemoteEventType::kNone) {
    return RfStateName(remoteType);
  }

  switch (receiverType) {
    case rf::ReceiverEventType::kCandidateStarted:
      return "rf_candidate_started";
    case rf::ReceiverEventType::kCandidateUpdated:
      return "rf_candidate_updated";
    case rf::ReceiverEventType::kRepeatedPress:
      return "rf_repeat";
    case rf::ReceiverEventType::kConflict:
      return "rf_conflict";
    case rf::ReceiverEventType::kDecodeFailed:
      return "rf_decode_failed";
    case rf::ReceiverEventType::kAccepted:
      return "rf_received";
    default:
      return "none";
  }
}

const char *ReceiverStateMessage(remotes::RemoteEventType remoteType,
                                 rf::ReceiverEventType receiverType) {
  if (remoteType != remotes::RemoteEventType::kNone) {
    return RfStateMessage(remoteType);
  }

  switch (receiverType) {
    case rf::ReceiverEventType::kCandidateStarted:
      return "RF frame decoded, waiting for repeat confirmation";
    case rf::ReceiverEventType::kCandidateUpdated:
      return "RF frame repeated, close to acceptance";
    case rf::ReceiverEventType::kRepeatedPress:
      return "RF signal received, repeat press filtered";
    case rf::ReceiverEventType::kConflict:
      return "RF signal received, conflicting frame sequence";
    case rf::ReceiverEventType::kDecodeFailed:
      return "RF signal detected but frame could not be decoded";
    case rf::ReceiverEventType::kAccepted:
      return "RF signal received";
    default:
      return "No RF signal captured yet";
  }
}

}  // namespace

const char *RfProtocolName(rf::RfProtocol protocol) {
  switch (protocol) {
    case rf::RfProtocol::kEv1527:
      return "ev1527";
    default:
      return "unknown";
  }
}

const char *DecodeStatusName(rf::RfDecodeStatus status) {
  switch (status) {
    case rf::RfDecodeStatus::kOk:
      return "ok";
    case rf::RfDecodeStatus::kEmptyFrame:
      return "empty_frame";
    case rf::RfDecodeStatus::kInvalidSync:
      return "invalid_sync";
    case rf::RfDecodeStatus::kInvalidBitCount:
      return "invalid_bit_count";
    case rf::RfDecodeStatus::kInvalidTiming:
      return "invalid_timing";
    case rf::RfDecodeStatus::kOverflow:
      return "overflow";
    default:
      return "unknown";
  }
}

void WebServerService::HandleDevice() {
  DynamicJsonDocument document(512);
  BuildDeviceDocument(document);
  SendJson(document);
}

void WebServerService::BuildDeviceDocument(JsonDocument &document) const {
  const auto &product = identity::GetProductIdentity();
  document["productName"] = product.productName;
  document["pid"] = product.pid;
  document["firmwareVersion"] = product.firmwareVersion;
  document["hardwareRevision"] = product.hardwareRevision;
  document["deviceId"] = deviceIdentity_.deviceId;
  document["macAddress"] = deviceIdentity_.macAddress;
  document["hostName"] = wifiManager_.HostName();
  document["bleName"] = deviceIdentity_.bleProvisioningName;
  document["buildChannel"] = config::kBuildChannel;
  document["bleMode"] = "wifi_only";
  document["rfDiagnosticsEnabled"] = config::kEnableRfDiagnosticsUi;
  document["rfProfileProvisioningEnabled"] =
      config::kEnableRfProfileProvisioning;
  document["lanProvisioningEnabled"] = true;
}

void WebServerService::HandleStatus() {
  DynamicJsonDocument document(4096);
  BuildStatusDocument(document);
  SendJson(document);
}

void WebServerService::BuildStatusDocument(JsonDocument &document) const {
  const uint32_t nowMs = millis();
  const auto &espNowStats = espNowService_.stats();
  AppendNurseStatus(document);
  document["apMode"] = wifiManager_.IsAccessPointMode();
  document["wifiConnected"] = wifiManager_.IsStationConnected();
  document["mqttConnected"] = mqttService_.IsConnected();
  document["heapFree"] = ESP.getFreeHeap();
  document["heapMaxBlock"] = ESP.getMaxAllocHeap();  // biggest single block: what a reply can use
  document["uptimeS"] = millis() / 1000;
  document["resetReason"] = static_cast<int>(esp_reset_reason());  // 1 power-on, 3 sw, 4 panic, 5-7 watchdog
  // Wiring check: reset button level (1 = released, 0 = pressed to GND) and the level the
  // firmware drives on the relay pin (0 = LOW = relay on for a low-trigger module).
  JsonObject pins = document.createNestedObject("pins");
  pins["resetGpio"] = static_cast<int>(board::kBoardProfile.pins.factoryResetGpio);
  pins["resetLevel"] = digitalRead(static_cast<int>(board::kBoardProfile.pins.factoryResetGpio));
  pins["relayGpio"] = static_cast<int>(board::kBoardProfile.pins.relayGpio);
  pins["relayDriven"] = static_cast<int>((REG_READ(GPIO_OUT_REG) >> board::kBoardProfile.pins.relayGpio) & 1U);
  pins["relayOutputEnabled"] = static_cast<int>((REG_READ(GPIO_ENABLE_REG) >> board::kBoardProfile.pins.relayGpio) & 1U);
  document["espNowReady"] = espNowStats.ready;
  document["espNowEnabled"] = espNowStats.enabled;
  document["espNowPeerConfigured"] = espNowStats.peerConfigured;
  document["espNowSent"] = espNowStats.sentCount;
  document["espNowFailed"] = espNowStats.failCount;
  document["espNowStatus"] = espNowStats.lastStatus;
  document["espNowPeerMac"] = espNowStats.peerMac;
  document["bleProvisioningActive"] = bleProvisioning_.IsActive();
  document["otaBusy"] = otaManager_.IsBusy();
  document["otaPhase"] = otaManager_.Phase();
  document["otaMessage"] = otaManager_.Message();
  document["apSsid"] = wifiManager_.AccessPointSsid();
  document["stationSsid"] = wifiManager_.StationSsid();
  document["activeCalls"] = static_cast<uint32_t>(callManager_.ActiveCount());
  document["attendedHistory"] =
      static_cast<uint32_t>(callManager_.AttendedHistoryCount());
  document["pairedRemotes"] =
      static_cast<uint32_t>(remoteService_.repository().Count());
  document["savedRfProfiles"] =
      config::kEnableRfProfileProvisioning
          ? static_cast<uint32_t>(remoteService_.rf_profiles().Count())
          : 0U;
  document["learningActive"] = remoteService_.IsLearningActive();
  document["learningCandidateReady"] = remoteService_.IsLearningCandidateReady();
  document["learningRemainingMs"] = remoteService_.LearningRemainingMs(nowMs);
  document["learningSecondsRemaining"] =
      (remoteService_.LearningRemainingMs(nowMs) + 999U) / 1000U;
  if (remoteService_.IsLearningCandidateReady()) {
    const auto &candidate = remoteService_.LearningCandidate();
    char candidateRawCodeHex[16]{};
    char candidateRemoteIdHex[16]{};
    std::snprintf(candidateRawCodeHex, sizeof(candidateRawCodeHex), "0x%06" PRIX32,
                  candidate.rawCode);
    std::snprintf(candidateRemoteIdHex, sizeof(candidateRemoteIdHex), "0x%05" PRIX32,
                  candidate.remoteId);
    document["learningCandidateRawCodeHex"] = candidateRawCodeHex;
    document["learningCandidateRemoteIdHex"] = candidateRemoteIdHex;
    document["learningCandidateButtonCode"] = candidate.buttonCode;
    document["learningCandidateBitLength"] = candidate.bitLength;
  }
  document["lastRfSeen"] = lastRfObservation_.valid;
  if (lastRfObservation_.valid) {
    char rawCodeHex[16]{};
    char remoteIdHex[16]{};
    std::snprintf(rawCodeHex, sizeof(rawCodeHex), "0x%06" PRIX32,
                  lastRfObservation_.receiverEvent.frame.rawCode);
    std::snprintf(remoteIdHex, sizeof(remoteIdHex), "0x%05" PRIX32,
                  lastRfObservation_.receiverEvent.frame.remoteId);
    document["lastRfState"] = ReceiverStateName(
        lastRfObservation_.remoteEvent.type, lastRfObservation_.receiverEvent.type);
    document["lastRfMessage"] = ReceiverStateMessage(
        lastRfObservation_.remoteEvent.type, lastRfObservation_.receiverEvent.type);
    document["lastRfRawCodeHex"] = rawCodeHex;
    document["lastRfRemoteIdHex"] = remoteIdHex;
    document["lastRfButtonCode"] = lastRfObservation_.receiverEvent.frame.buttonCode;
    document["lastRfBitLength"] = lastRfObservation_.receiverEvent.frame.bitLength;
    document["lastRfPulseLengthUs"] =
        lastRfObservation_.receiverEvent.frame.pulseLengthUs;
    document["lastRfProtocol"] =
        RfProtocolName(lastRfObservation_.receiverEvent.frame.protocol);
    document["lastRfDecodeStatusName"] =
        DecodeStatusName(lastRfObservation_.receiverEvent.decodeStatus);
    document["lastRfRepeatCount"] = lastRfObservation_.receiverEvent.frame.repeatCount;
    document["lastRfMatchCount"] = lastRfObservation_.receiverEvent.matchCount;
    document["lastRfDecodeStatus"] =
        static_cast<uint8_t>(lastRfObservation_.receiverEvent.decodeStatus);
    document["lastRfAgeMs"] = nowMs - lastRfObservation_.observedAtMs;
    document["lastRfRemoteSlot"] = lastRfObservation_.remoteEvent.remote.slot;
    document["lastRfRemoteName"] = lastRfObservation_.remoteEvent.remote.name;
    document["lastRfBedId"] = lastRfObservation_.remoteEvent.remote.bedId;
    document["lastRfRemoteType"] =
        remotes::RemoteButtonTypeName(lastRfObservation_.remoteEvent.remote.type);
  }
}

void WebServerService::HandleLastRf() {
  DynamicJsonDocument document(4096);
  BuildLastRfDocument(document);
  SendJson(document);
}

void WebServerService::BuildLastRfDocument(JsonDocument &document) const {
  const uint32_t nowMs = millis();
  document["seen"] = lastRfObservation_.valid;
  if (!lastRfObservation_.valid) {
    return;
  }

  const auto &rfEvent = lastRfObservation_.receiverEvent;
  const auto &remoteEvent = lastRfObservation_.remoteEvent;

  char rawCodeHex[16]{};
  char remoteIdHex[16]{};
  std::snprintf(rawCodeHex, sizeof(rawCodeHex), "0x%06" PRIX32,
                rfEvent.frame.rawCode);
  std::snprintf(remoteIdHex, sizeof(remoteIdHex), "0x%05" PRIX32,
                rfEvent.frame.remoteId);

  document["state"] = ReceiverStateName(remoteEvent.type, rfEvent.type);
  document["message"] = ReceiverStateMessage(remoteEvent.type, rfEvent.type);
  document["ageMs"] = nowMs - lastRfObservation_.observedAtMs;
  document["rawCodeHex"] = rawCodeHex;
  document["remoteIdHex"] = remoteIdHex;
  document["buttonCode"] = rfEvent.frame.buttonCode;
  document["bitLength"] = rfEvent.frame.bitLength;
  document["pulseLengthUs"] = rfEvent.frame.pulseLengthUs;
  document["protocol"] = RfProtocolName(rfEvent.frame.protocol);
  document["decodeStatusName"] = DecodeStatusName(rfEvent.decodeStatus);
  document["repeatCount"] = rfEvent.frame.repeatCount;
  document["matchCount"] = rfEvent.matchCount;
  document["decodeStatus"] = static_cast<uint8_t>(rfEvent.decodeStatus);
  document["remoteSlot"] = remoteEvent.remote.slot;
  document["remoteName"] = remoteEvent.remote.name;
  document["remoteType"] = remotes::RemoteButtonTypeName(remoteEvent.remote.type);
  document["siteId"] = remoteEvent.remote.siteId;
  document["wardId"] = remoteEvent.remote.wardId;
  document["roomId"] = remoteEvent.remote.roomId;
  document["bedId"] = remoteEvent.remote.bedId;
  if (config::kEnableRfDiagnosticsUi) {
    document["shortestPulseUs"] = rfEvent.shortestPulseUs;
    document["pulseCount"] = static_cast<uint32_t>(rfEvent.capture.pulseCount);
    document["startedHigh"] = rfEvent.capture.startedHigh;
    char signature[rf::kRfProfileSignatureLength]{};
    rf::RfProfileRepository::BuildSignature(rfEvent, signature,
                                            sizeof(signature));
    document["signature"] = signature;

    JsonArray pulses = document.createNestedArray("pulses");
    for (size_t index = 0; index < rfEvent.capture.pulseCount; ++index) {
      pulses.add(rfEvent.capture.pulses[index]);
    }
  }
}

void WebServerService::HandleConfig() {
  StaticJsonDocument<512> document;
  FillConfigDocument(document);
  SendJson(document);
}

void WebServerService::HandleProvisioningInfo() {
  DynamicJsonDocument document(384);
  BuildProvisioningDocument(document);
  SendJson(document);
}

void WebServerService::BuildProvisioningDocument(JsonDocument &document) const {
  document["deviceId"] = deviceIdentity_.deviceId;
  document["pid"] = identity::GetProductIdentity().pid;
  document["apSsid"] = wifiManager_.AccessPointSsid();
  document["hostName"] = wifiManager_.HostName();
  document["bleName"] = deviceIdentity_.bleProvisioningName;
  document["bleMode"] = "wifi_only";
  document["lanProvisioningReady"] = wifiManager_.IsStationConnected();
  document["stationConnected"] = wifiManager_.IsStationConnected();
  document["httpPort"] = 80;
  document["configEndpoint"] = "/api/v1/config";
  document["discoveryEndpoint"] = "/api/v1/provisioning/info";
  document["mdnsService"] = "_jnx-rfnc._tcp";
  document["provisioningReady"] = true;
  JsonArray methods = document.createNestedArray("methods");
  methods.add("ap");
  methods.add("ble_wifi_only");
  methods.add("lan_http");
}

namespace {

// One list entry each: shared by the chunked HTTP replies and the MQTT telemetry documents.
template <typename Record>
void FillRemote(JsonObject entry, const Record &r) {
  entry["slot"] = r.slot;
  entry["rawCode"] = r.rawCode;
  entry["remoteId"] = r.remoteId;
  entry["buttonCode"] = r.buttonCode;
  entry["name"] = r.name;
  entry["type"] = static_cast<uint8_t>(r.type);
  entry["typeName"] = remotes::RemoteButtonTypeName(r.type);
  entry["siteId"] = r.siteId;
  entry["wardId"] = r.wardId;
  entry["roomId"] = r.roomId;
  entry["bedId"] = r.bedId;
  entry["enabled"] = r.enabled;
  entry["lastSeenAtMs"] = r.lastSeenAtMs;
  entry["pressCountLifetime"] = r.pressCountLifetime;
}

template <typename Record>
void FillCall(JsonObject entry, const Record &r, uint32_t nowMs) {
  entry["callId"] = r.callId;
  entry["remoteSlot"] = r.remoteSlot;
  entry["status"] = static_cast<uint8_t>(r.status);
  entry["statusName"] = CallStatusName(r.status);
  entry["pressCount"] = r.pressCount;
  entry["firstPressedAtMs"] = r.firstPressedAtMs;
  entry["lastPressedAtMs"] = r.lastPressedAtMs;
  entry["firstPressedAgeMs"] = nowMs - r.firstPressedAtMs;
  entry["lastPressedAgeMs"] = nowMs - r.lastPressedAtMs;
  entry["responseDurationMs"] = r.responseDurationMs;
  entry["remoteName"] = r.remoteName;
  entry["bedId"] = r.bedId;
  entry["wardId"] = r.wardId;
  entry["createdAt"] = r.createdEpoch;
  entry["lastPressedAt"] = r.lastPressedEpoch;
  entry["overdue"] = r.overdue;
  entry["buttonType"] = static_cast<uint8_t>(r.buttonType);
  entry["buttonTypeName"] = remotes::RemoteButtonTypeName(r.buttonType);
}

template <typename Record>
void FillHistory(JsonObject entry, const Record &r) {
  entry["callId"] = r.callId;
  entry["remoteSlot"] = r.remoteSlot;
  entry["remoteId"] = r.remoteId;
  entry["remoteName"] = r.remoteName;
  entry["bedId"] = r.bedId;
  entry["buttonType"] = static_cast<uint8_t>(r.buttonType);
  entry["buttonTypeName"] = remotes::RemoteButtonTypeName(r.buttonType);
  entry["firstPressedAtMs"] = r.firstPressedAtMs;
  entry["lastPressedAtMs"] = r.lastPressedAtMs;
  entry["attendedAtMs"] = r.attendedAtMs;
  entry["responseDurationMs"] = r.responseDurationMs;
  entry["pressCount"] = r.pressCount;
  entry["wardId"] = r.wardId;
  entry["createdAt"] = r.createdEpoch;
  entry["attendedAt"] = r.attendedEpoch;
  entry["overdue"] = r.overdue;
  entry["attendMethod"] = calls::AttendMethodName(r.method);
  entry["attendedBy"] = r.attendedBy;
}

}  // namespace

void WebServerService::HandleRemotes() {
  const auto *records = remoteService_.repository().Records();
  BeginJsonList("remotes");
  bool first = true;
  for (size_t index = 0; index < remotes::kMaxRemotes; ++index) {
    if (records[index].slot == 0) continue;
    StaticJsonDocument<768> item;
    FillRemote(item.to<JsonObject>(), records[index]);
    SendJsonListItem(item, first);
    first = false;
  }
  EndJsonList();
}

void WebServerService::BuildRemotesDocument(JsonDocument &document) const {
  JsonArray remotesArray = document.createNestedArray("remotes");
  const auto *records = remoteService_.repository().Records();
  for (size_t index = 0; index < remotes::kMaxRemotes; ++index) {
    if (records[index].slot == 0) continue;
    FillRemote(remotesArray.createNestedObject(), records[index]);
  }
}

void WebServerService::HandleCalls() {
  const uint32_t nowMs = millis();
  const auto *records = callManager_.Records();
  BeginJsonList("calls");
  bool first = true;
  for (size_t index = 0; index < calls::kMaxActiveCalls; ++index) {
    if (!records[index].occupied) continue;
    StaticJsonDocument<1024> item;
    FillCall(item.to<JsonObject>(), records[index], nowMs);
    SendJsonListItem(item, first);
    first = false;
  }
  EndJsonList();
}

void WebServerService::BuildCallsDocument(JsonDocument &document) const {
  const uint32_t nowMs = millis();
  JsonArray callsArray = document.createNestedArray("calls");
  const auto *records = callManager_.Records();
  for (size_t index = 0; index < calls::kMaxActiveCalls; ++index) {
    if (!records[index].occupied) continue;
    FillCall(callsArray.createNestedObject(), records[index], nowMs);
  }
}

void WebServerService::HandleCallHistory() {
  const auto *records = callManager_.AttendedRecords();
  BeginJsonList("history");
  bool first = true;
  for (size_t index = 0; index < calls::kMaxAttendedCallHistory; ++index) {
    if (!records[index].occupied) continue;
    StaticJsonDocument<1024> item;
    FillHistory(item.to<JsonObject>(), records[index]);
    SendJsonListItem(item, first);
    first = false;
  }
  EndJsonList();
}

void WebServerService::BuildCallHistoryDocument(JsonDocument &document) const {
  BuildCallHistoryDocument(document, calls::kMaxAttendedCallHistory);
}

void WebServerService::BuildCallHistoryDocument(JsonDocument &document,
                                                size_t limit) const {
  JsonArray historyArray = document.createNestedArray("history");
  const auto *records = callManager_.AttendedRecords();
  for (size_t index = 0; index < calls::kMaxAttendedCallHistory && index < limit; ++index) {
    if (!records[index].occupied) continue;
    FillHistory(historyArray.createNestedObject(), records[index]);
  }
}

void WebServerService::PublishTelemetryTopics(
    const config::ReceiverSettings &settings) {
  if (!mqttService_.IsConnected()) {
    return;
  }
  // Cloud alerts broker (TLS 8883): send only status and call events, never the
  // whole history / remote list every 30 s over the home internet line.
  if (settings.mqttPort == 8883) {
    return;
  }

  {
    DynamicJsonDocument document(512);
    BuildDeviceDocument(document);
    mqttService_.PublishJsonTopic(settings, "telemetry/device", document, true);
  }
  {
    DynamicJsonDocument document(4096);
    BuildStatusDocument(document);
    mqttService_.PublishJsonTopic(settings, "telemetry/status", document, true);
  }
  {
    DynamicJsonDocument document(4096);
    BuildLastRfDocument(document);
    mqttService_.PublishJsonTopic(settings, "telemetry/rf/last", document, true);
  }
  {
    DynamicJsonDocument document(384);
    BuildProvisioningDocument(document);
    mqttService_.PublishJsonTopic(settings, "telemetry/provisioning", document,
                                  true);
  }
  {
    DynamicJsonDocument document(12288);
    BuildRemotesDocument(document);
    mqttService_.PublishJsonTopic(settings, "telemetry/remotes", document, true);
  }
  {
    DynamicJsonDocument document(16384);
    BuildCallsDocument(document);
    mqttService_.PublishJsonTopic(settings, "telemetry/calls/active", document,
                                  true);
  }
  {
    DynamicJsonDocument document(6144);
    BuildCallHistoryDocument(document, 10);   // MQTT: the last 10; the app keeps the rest
    mqttService_.PublishJsonTopic(settings, "telemetry/calls/history", document,
                                  true);
  }
}

}  // namespace web
