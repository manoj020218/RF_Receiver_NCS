#pragma once

#include <ArduinoJson.h>

#include "events/SystemEvent.h"

namespace events {

void WriteEventPayload(JsonObject document, const SystemEvent &event);

}  // namespace events
