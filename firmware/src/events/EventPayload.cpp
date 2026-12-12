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
    default:
      return "unknown";
  }
}

void WriteEventPayload(JsonObject document, const SystemEvent &event) {
  if (event.callId[0] != '\0') document["callId"] = event.callId;
  if (event.remoteName[0] != '\0') document["remoteName"] = event.remoteName;
  if (event.bedId[0] != '\0') document["bedId"] = event.bedId;
  if (event.message[0] != '\0') document["message"] = event.message;
  if (event.remoteSlot != 0) document["remoteSlot"] = event.remoteSlot;
  if (event.repeatCount != 0) document["repeatCount"] = event.repeatCount;
  if (event.pairedRemotes != 0) document["pairedRemotes"] = event.pairedRemotes;
  if (event.activeCalls != 0) document["activeCalls"] = event.activeCalls;
  if (event.type == SystemEventType::kDeviceHealth) {
    document["wifiConnected"] = event.wifiConnected != 0;
    document["mqttConnected"] = event.mqttConnected != 0;
  }
}

}  // namespace events
