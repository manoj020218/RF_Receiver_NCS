// Maintenance from the app (0.3.0): restart and factory reset.
#include "web/WebServerService.h"

#include <Arduino.h>
#include <LittleFS.h>
#include <nvs_flash.h>

#include <cstring>

#include "web/WebServerShared.h"

namespace web {

void WebServerService::HandleRestart() {
  Server().send(200, "application/json", "{\"status\":\"restarting\"}");
  delay(400);   // let the reply leave
  ESP.restart();
}

/* Forgets every remote, call, history entry, setting and the Wi-Fi network.
 * The device ID (from the chip's MAC) and the web page stay. Body {"confirm":"RESET"}. */
void WebServerService::HandleFactoryReset() {
  DynamicJsonDocument request(128);
  if (deserializeJson(request, Server().arg("plain")) ||
      std::strcmp(request["confirm"] | "", "RESET") != 0) {
    Server().send(400, "application/json", "{\"error\":\"send {\\\"confirm\\\":\\\"RESET\\\"}\"}");
    return;
  }
  for (const char *path : {"/remotes.bin", "/active_calls.bin", "/attended_calls.bin",
                           "/rf_profiles.bin", "/config/backup.json"}) {
    LittleFS.remove(path);
  }
  nvs_flash_erase();   // network, nurse settings, mode
  Server().send(200, "application/json", "{\"status\":\"factory_reset\"}");
  delay(400);
  ESP.restart();
}

}  // namespace web
