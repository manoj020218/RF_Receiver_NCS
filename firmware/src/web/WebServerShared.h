#pragma once

#include <ArduinoJson.h>
#include <WebServer.h>

namespace web {

WebServer &Server();
void SendJson(const JsonDocument &document);

}  // namespace web
