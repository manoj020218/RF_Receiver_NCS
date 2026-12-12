#include "web/WebServerService.h"

#include <Arduino.h>
#include <cinttypes>

#include <cstdio>
#include <cstring>

#include "web/WebServerShared.h"

namespace web {

namespace {

const char *ProfileKindName(rf::RfProfileKind kind) {
  switch (kind) {
    case rf::RfProfileKind::kEv1527Decoded:
      return "ev1527_decoded";
    case rf::RfProfileKind::kDecodedOther:
      return "decoded_other";
    case rf::RfProfileKind::kRawPulseProfile:
      return "raw_pulse_profile";
    default:
      return "unknown_raw";
  }
}

const char *ProtocolName(rf::RfProtocol protocol) {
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

const char *RemoteButtonTypeName(uint8_t type) {
  switch (static_cast<remotes::RemoteButtonType>(type)) {
    case remotes::RemoteButtonType::kSos:
      return "sos";
    case remotes::RemoteButtonType::kNurseCall:
      return "nurse_call";
    case remotes::RemoteButtonType::kServiceCall:
      return "service_call";
    case remotes::RemoteButtonType::kFood:
      return "food";
    case remotes::RemoteButtonType::kWater:
      return "water";
    case remotes::RemoteButtonType::kToiletAssistance:
      return "toilet_assistance";
    case remotes::RemoteButtonType::kHousekeeping:
      return "housekeeping";
    case remotes::RemoteButtonType::kCustom:
      return "custom";
    default:
      return "unknown";
  }
}

}  // namespace

void WebServerService::HandleRfProfiles() {
  DynamicJsonDocument document(8192);
  JsonArray profiles = document.createNestedArray("profiles");
  const auto *records = remoteService_.rf_profiles().Records();
  for (size_t index = 0; index < rf::kMaxRfProfiles; ++index) {
    if (records[index].slot == 0) {
      continue;
    }

    JsonObject entry = profiles.createNestedObject();
    char rawCodeHex[16]{};
    char remoteIdHex[16]{};
    std::snprintf(rawCodeHex, sizeof(rawCodeHex), "0x%06" PRIX32,
                  records[index].rawCode);
    std::snprintf(remoteIdHex, sizeof(remoteIdHex), "0x%05" PRIX32,
                  records[index].remoteId);
    entry["slot"] = records[index].slot;
    entry["name"] = records[index].name;
    entry["notes"] = records[index].notes;
    entry["kind"] = ProfileKindName(records[index].kind);
    entry["protocol"] = ProtocolName(records[index].protocol);
    entry["decodeStatus"] = DecodeStatusName(records[index].decodeStatus);
    entry["rawCodeHex"] = rawCodeHex;
    entry["remoteIdHex"] = remoteIdHex;
    entry["buttonCode"] = records[index].buttonCode;
    entry["bitLength"] = records[index].bitLength;
    entry["pulseLengthUs"] = records[index].pulseLengthUs;
    entry["shortestPulseUs"] = records[index].shortestPulseUs;
    entry["pulseCount"] = records[index].pulseCount;
    entry["startedHigh"] = records[index].startedHigh;
    entry["signature"] = records[index].signature;
    entry["siteId"] = records[index].siteId;
    entry["wardId"] = records[index].wardId;
    entry["roomId"] = records[index].roomId;
    entry["bedId"] = records[index].bedId;
    entry["remoteButtonType"] = records[index].remoteButtonType;
    entry["remoteButtonTypeName"] =
        RemoteButtonTypeName(records[index].remoteButtonType);
    entry["enabled"] = records[index].enabled;
    entry["syntheticRemoteSlot"] =
        rf::ProfileSlotToRemoteSlot(records[index].slot);
    entry["createdAtMs"] = records[index].createdAtMs;
    entry["lastSeenAtMs"] = records[index].lastSeenAtMs;
  }

  SendJson(document);
}

void WebServerService::HandleRfProfileSave() {
  if (!lastRfObservation_.valid) {
    Server().send(409, "application/json",
                  "{\"status\":\"no_rf_observation\"}");
    return;
  }

  StaticJsonDocument<384> request;
  if (deserializeJson(request, Server().arg("plain")) != DeserializationError::Ok) {
    Server().send(400, "application/json", "{\"status\":\"invalid_json\"}");
    return;
  }

  rf::RfProfileMetadata metadata{};
  const auto &settings = configManager_.settings();
  strlcpy(metadata.name, request["name"] | "", sizeof(metadata.name));
  strlcpy(metadata.notes, request["notes"] | "", sizeof(metadata.notes));
  strlcpy(metadata.siteId, request["siteId"] | settings.siteId,
          sizeof(metadata.siteId));
  strlcpy(metadata.wardId, request["wardId"] | settings.wardId,
          sizeof(metadata.wardId));
  strlcpy(metadata.roomId, request["roomId"] | settings.roomId,
          sizeof(metadata.roomId));
  strlcpy(metadata.bedId, request["bedId"] | "", sizeof(metadata.bedId));
  metadata.remoteButtonType = request["type"] |
                              static_cast<uint8_t>(
                                  remotes::RemoteButtonType::kUnknown);
  metadata.enabled = request["enabled"] | true;
  if (metadata.name[0] == '\0') {
    Server().send(400, "application/json", "{\"status\":\"name_required\"}");
    return;
  }

  const auto result = remoteService_.SaveRfProfile(lastRfObservation_.receiverEvent,
                                                   metadata, millis());
  switch (result.status) {
    case rf::RfProfileSaveStatus::kSaved:
      Server().send(200, "application/json", "{\"status\":\"profile_saved\"}");
      return;
    case rf::RfProfileSaveStatus::kDuplicate:
      Server().send(200, "application/json",
                    "{\"status\":\"profile_updated\"}");
      return;
    case rf::RfProfileSaveStatus::kCapacityFull:
      Server().send(409, "application/json", "{\"status\":\"capacity_full\"}");
      return;
    default:
      Server().send(409, "application/json",
                    "{\"status\":\"invalid_observation\"}");
      return;
  }
}

}  // namespace web
