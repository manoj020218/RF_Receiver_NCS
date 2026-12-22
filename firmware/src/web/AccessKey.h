#pragma once

#include <Arduino.h>

// Optional access PIN for the local API (0.5.0). The app sends
// X-Access-Key: sha256hex("<deviceId>:<PIN>"); the receiver stores only that key (NVS),
// never the PIN. Empty = no PIN (open, as before). A factory reset erases it.
namespace accesspin {

const String &Key();
bool IsSet();
bool Matches(const String &given);
bool Set(const String &key);   // "" clears; otherwise 64 lowercase hex characters

}  // namespace accesspin
