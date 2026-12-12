#pragma once

#include <cstddef>
#include <cstdint>

#include "events/SystemEvent.h"

namespace connectivity::espnow {

inline constexpr uint8_t kProtocolVersion = 1;
inline constexpr size_t kPayloadCapacity = 176;

struct Packet {
  uint8_t protocolVersion = kProtocolVersion;
  uint8_t eventType = 0;
  uint16_t payloadLength = 0;
  uint32_t sequenceNumber = 0;
  uint32_t uptimeMs = 0;
  char deviceId[24]{};
  char payload[kPayloadCapacity]{};
  uint16_t crc16 = 0;
};

bool BuildPacket(Packet &packet, const char *deviceId,
                 const events::SystemEvent &event, uint32_t sequenceNumber);
size_t PacketSize(const Packet &packet);

}  // namespace connectivity::espnow
