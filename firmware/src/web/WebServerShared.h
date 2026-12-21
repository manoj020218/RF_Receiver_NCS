#pragma once

#include <ArduinoJson.h>
#include <WebServer.h>

namespace web {

WebServer &Server();
void SendJson(const JsonDocument &document);
void BeginJsonList(const char *name);
void SendJsonListItem(const JsonDocument &item, bool first);
void EndJsonList();

}  // namespace web
