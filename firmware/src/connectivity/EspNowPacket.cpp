#include "connectivity/EspNowPacket.h"

#include <ArduinoJson.h>

#include <cstring>

#include "events/EventPayload.h"

namespace connectivity::espnow {

namespace {

uint16_t ComputeCrc16(const uint8_t *data, size_t length) {
  uint16_t crc = 0xFFFF;
  for (size_t index = 0; index < length; ++index) {
    crc ^= static_cast<uint16_t>(data[index]) << 8;
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x8000U) != 0U ? static_cast<uint16_t>((crc << 1U) ^ 0x1021U)
                                  : static_cast<uint16_t>(crc << 1U);
    }
  }
  return crc;
}

}  // namespace

bool BuildPacket(Packet &packet, const char *deviceId,
                 const events::SystemEvent &event, uint32_t sequenceNumber) {
  packet = {};
  packet.protocolVersion = kProtocolVersion;
  packet.eventType = static_cast<uint8_t>(event.type);
  packet.sequenceNumber = sequenceNumber;
  packet.uptimeMs = event.uptimeMs;
  std::strncpy(packet.deviceId, deviceId == nullptr ? "" : deviceId,
               sizeof(packet.deviceId) - 1);

  StaticJsonDocument<256> payloadDoc;
  JsonObject payloadObject = payloadDoc.to<JsonObject>();
  events::WriteEventPayload(payloadObject, event);
  const size_t written = serializeJson(payloadDoc, packet.payload,
                                       sizeof(packet.payload));
  if (written == 0 || written >= sizeof(packet.payload)) return false;

  packet.payloadLength = static_cast<uint16_t>(written);
  packet.crc16 = ComputeCrc16(reinterpret_cast<const uint8_t *>(&packet),
                              PacketSize(packet) - sizeof(packet.crc16));
  return true;
}

size_t PacketSize(const Packet &packet) {
  return offsetof(Packet, payload) + packet.payloadLength + sizeof(packet.crc16);
}

}  // namespace connectivity::espnow
