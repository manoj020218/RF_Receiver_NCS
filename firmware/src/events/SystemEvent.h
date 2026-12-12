#pragma once

#include <cstdint>

namespace events {

enum class SystemEventType : uint8_t {
  kUnknown = 0,
  kCallActivated,
  kCallRepeated,
  kCallAttended,
  kCallCleared,
  kRemoteAdded,
  kRemoteDeleted,
  kDeviceOnline,
  kDeviceHealth,
};

struct SystemEvent {
  SystemEventType type = SystemEventType::kUnknown;
  char callId[24]{};
  char remoteName[32]{};
  char bedId[16]{};
  char message[64]{};
  uint8_t remoteSlot = 0;
  uint16_t repeatCount = 0;
  uint16_t pairedRemotes = 0;
  uint16_t activeCalls = 0;
  uint8_t wifiConnected = 0;
  uint8_t mqttConnected = 0;
  uint32_t uptimeMs = 0;
};

const char *EventTypeName(SystemEventType type);

}  // namespace events
