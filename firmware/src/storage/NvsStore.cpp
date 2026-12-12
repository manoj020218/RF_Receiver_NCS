#include "storage/NvsStore.h"

#include <Preferences.h>

namespace storage {

namespace {

bool OpenPreferences(Preferences &prefs, const char *nameSpace, bool readOnly) {
  return nameSpace != nullptr && prefs.begin(nameSpace, readOnly);
}

}  // namespace

bool NvsStore::ReadU32(const char *nameSpace, const char *key,
                       uint32_t &value) const {
  Preferences prefs;
  if (!OpenPreferences(prefs, nameSpace, true) || key == nullptr) {
    return false;
  }

  if (!prefs.isKey(key)) {
    prefs.end();
    return false;
  }

  value = prefs.getUInt(key, 0);
  prefs.end();
  return true;
}

bool NvsStore::WriteU32(const char *nameSpace, const char *key, uint32_t value) {
  Preferences prefs;
  if (!OpenPreferences(prefs, nameSpace, false) || key == nullptr) {
    return false;
  }

  const size_t written = prefs.putUInt(key, value);
  prefs.end();
  return written == sizeof(uint32_t);
}

bool NvsStore::ReadBytes(const char *nameSpace, const char *key, void *value,
                         size_t valueSize) const {
  Preferences prefs;
  if (!OpenPreferences(prefs, nameSpace, true) || key == nullptr ||
      value == nullptr || valueSize == 0 || !prefs.isKey(key)) {
    return false;
  }

  const size_t read = prefs.getBytes(key, value, valueSize);
  prefs.end();
  return read == valueSize;
}

bool NvsStore::WriteBytes(const char *nameSpace, const char *key,
                          const void *value, size_t valueSize) {
  Preferences prefs;
  if (!OpenPreferences(prefs, nameSpace, false) || key == nullptr ||
      value == nullptr || valueSize == 0) {
    return false;
  }

  const size_t written = prefs.putBytes(key, value, valueSize);
  prefs.end();
  return written == valueSize;
}

bool NvsStore::ReadString(const char *nameSpace, const char *key, char *value,
                          size_t valueSize) const {
  Preferences prefs;
  if (!OpenPreferences(prefs, nameSpace, true) || key == nullptr ||
      value == nullptr || valueSize == 0) {
    return false;
  }

  if (!prefs.isKey(key)) {
    prefs.end();
    return false;
  }

  const size_t read = prefs.getString(key, value, valueSize);
  prefs.end();
  return read > 0;
}

bool NvsStore::WriteString(const char *nameSpace, const char *key,
                           const char *value) {
  Preferences prefs;
  if (!OpenPreferences(prefs, nameSpace, false) || key == nullptr ||
      value == nullptr) {
    return false;
  }

  const size_t written = prefs.putString(key, value);
  prefs.end();
  return written == strlen(value);
}

bool NvsStore::Remove(const char *nameSpace, const char *key) {
  Preferences prefs;
  if (!OpenPreferences(prefs, nameSpace, false) || key == nullptr) {
    return false;
  }

  const bool removed = prefs.remove(key);
  prefs.end();
  return removed;
}

}  // namespace storage
