#include "web/AccessKey.h"

#include <Preferences.h>

namespace accesspin {

namespace {
String gKey;
bool gLoaded = false;
constexpr char kNamespace[] = "access";
}  // namespace

const String &Key() {
  if (!gLoaded) {
    Preferences prefs;
    if (prefs.begin(kNamespace, true)) {
      gKey = prefs.getString("key", "");
      prefs.end();
    }
    gLoaded = true;
  }
  return gKey;
}

bool IsSet() { return !Key().isEmpty(); }

bool Matches(const String &given) {
  const String &key = Key();
  if (key.isEmpty()) return true;
  if (given.length() != key.length()) return false;
  uint8_t diff = 0;
  for (size_t i = 0; i < key.length(); ++i) diff |= static_cast<uint8_t>(given[i] ^ key[i]);
  return diff == 0;
}

bool Set(const String &key) {
  if (!key.isEmpty()) {
    if (key.length() != 64) return false;
    for (size_t i = 0; i < key.length(); ++i) {
      const char c = key[i];
      if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
    }
  }
  Preferences prefs;
  if (!prefs.begin(kNamespace, false)) return false;
  const bool ok = key.isEmpty() ? (prefs.remove("key"), true) : prefs.putString("key", key) > 0;
  prefs.end();
  if (ok) {
    gKey = key;
    gLoaded = true;
  }
  return ok;
}

}  // namespace accesspin
