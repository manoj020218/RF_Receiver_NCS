#include "events/EventPayload.h"

namespace events {

const char *EventTypeName(SystemEventType type) {
  switch (type) {
    case SystemEventType::kCallActivated:
      return "call_activated";
    case SystemEventType::kCallRepeated:
      return "call_repeated";
    case SystemEventType::kCallAttended:
      return "call_attended";
    case SystemEventType::kCallCleared:
      return "call_cleared";
    case SystemEventType::kRemoteAdded:
      return "remote_added";
    case SystemEventType::kRemoteDeleted:
      return "remote_deleted";
    case SystemEventType::kDeviceOnline:
      return "device_online";
    case SystemEventType::kDeviceHealth:
      return "device_health";
    case SystemEventType::kCallOverdue:
      return "call_overdue";
    default:
      return "unknown";
  }
}

void WriteEventPayload(JsonObject document, const SystemEvent &event) {
  if (event.callId[0] != '\0') document["callId"] = event.callId;
  if (event.remoteName[0] != '\0') document["remoteName"] = event.remoteName;
  if (event.bedId[0] != '\0') document["bedId"] = event.bedId;
  if (event.wardId[0] != '\0') document["wardId"] = event.wardId;
  if (event.attendedBy[0] != '\0') document["attendedBy"] = event.attendedBy;
  if (event.attendMethod != nullptr) document["attendMethod"] = event.attendMethod;
  if (event.epoch != 0) document["at"] = event.epoch;
  if (event.callEpoch != 0) document["callAt"] = event.callEpoch;
  if (event.responseSeconds != 0) document["responseSeconds"] = event.responseSeconds;
  if (event.message[0] != '\0') document["message"] = event.message;
  if (event.remoteSlot != 0) document["remoteSlot"] = event.remoteSlot;
  if (event.buttonType != 0) document["buttonType"] = event.buttonType;
  if (event.repeatCount != 0) document["repeatCount"] = event.repeatCount;
  if (event.pairedRemotes != 0) document["pairedRemotes"] = event.pairedRemotes;
  if (event.activeCalls != 0) document["activeCalls"] = event.activeCalls;
  if (event.type == SystemEventType::kDeviceHealth) {
    document["wifiConnected"] = event.wifiConnected != 0;
    document["mqttConnected"] = event.mqttConnected != 0;
  }
}

}  // namespace events
