#pragma once

namespace config {

/* Erases buttons, calls, RF profiles and every setting (Wi-Fi, nurse settings, mode,
 * cloud login). The caller restarts the receiver afterwards. Used by the app
 * (POST /system/factory-reset) and by the reset button. */
void EraseEverything();

}  // namespace config
