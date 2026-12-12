#include "mqtt/MqttTopics.h"

#include <cstdio>

namespace mqtt {

void BuildTopic(char *buffer, size_t bufferSize,
                const config::ReceiverSettings &settings,
                const identity::DeviceIdentity &deviceIdentity, const char *pid,
                const char *suffix) {
  std::snprintf(buffer, bufferSize, "jenixone/v1/%s/%s/%s/%s/%s",
                settings.tenantId[0] == '\0' ? "default" : settings.tenantId,
                settings.siteId[0] == '\0' ? "unassigned" : settings.siteId, pid,
                deviceIdentity.deviceId, suffix);
}

}  // namespace mqtt

