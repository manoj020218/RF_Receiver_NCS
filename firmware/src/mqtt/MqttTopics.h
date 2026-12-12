#pragma once

#include <cstddef>

#include "config/ConfigTypes.h"
#include "identity/DeviceIdentity.h"

namespace mqtt {

void BuildTopic(char *buffer, size_t bufferSize, const config::ReceiverSettings &settings,
                const identity::DeviceIdentity &deviceIdentity, const char *pid,
                const char *suffix);

}  // namespace mqtt

