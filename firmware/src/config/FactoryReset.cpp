#include "config/FactoryReset.h"

#include <LittleFS.h>
#include <nvs_flash.h>

namespace config {

void EraseEverything() {
  for (const char *path : {"/remotes.bin", "/active_calls.bin", "/attended_calls.bin",
                           "/rf_profiles.bin", "/config/backup.json"}) {
    LittleFS.remove(path);
  }
  nvs_flash_erase();  // network, nurse settings, mode, cloud login
}

}  // namespace config
