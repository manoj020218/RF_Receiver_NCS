#pragma once

#include <ArduinoJson.h>

#include "config/ConfigTypes.h"
#include "events/SystemEvent.h"
#include "identity/DeviceIdentity.h"
#include "mqtt/MqttTypes.h"

namespace mqtt {

class MqttService {
 public:
  bool Begin(const identity::DeviceIdentity &deviceIdentity, const char *pid);
  void Tick(uint32_t nowMs, const config::ReceiverSettings &settings, bool wifiConnected);
  bool IsConnected() const;
  bool PopCommand(PendingCommand &command);
  bool PublishState(const config::ReceiverSettings &settings, size_t pairedRemotes,
                    size_t activeCalls, bool apMode);
  bool PublishJsonTopic(const config::ReceiverSettings &settings,
                        const char *suffix, JsonDocument &document,
                        bool retained);
  bool PublishSystemEvent(const config::ReceiverSettings &settings,
                          const events::SystemEvent &event);
  bool PublishEvent(const config::ReceiverSettings &settings, const char *eventType,
                    const char *message, const char *callId);
  bool PublishCommandAck(const config::ReceiverSettings &settings,
                         const char *correlationId, bool success,
                         const char *errorMessage);
  bool PublishOtaAck(const config::ReceiverSettings &settings,
                     const char *correlationId, bool success,
                     const char *appliedVersion, const char *errorMessage);

 private:
  void StorePending(CommandType type, const uint8_t *payload, unsigned int length,
                    const char *correlationId, const char *requestedVersion);
};

}  // namespace mqtt
