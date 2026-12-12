#include "storage/LittleFsStore.h"

#include <Arduino.h>

#include <cstdio>

#include <LittleFS.h>

namespace storage {

bool LittleFsStore::Begin(bool formatOnFail) {
  for (uint8_t attempt = 0; attempt < 2; ++attempt) {
    if (LittleFS.begin(false)) {
      return true;
    }
    LittleFS.end();
    delay(150);
  }

  if (!formatOnFail) {
    return false;
  }

  if (!LittleFS.format()) {
    return false;
  }

  LittleFS.end();
  delay(250);

  for (uint8_t attempt = 0; attempt < 3; ++attempt) {
    if (LittleFS.begin(false)) {
      return true;
    }
    LittleFS.end();
    delay(250);
  }

  return false;
}

bool LittleFsStore::Exists(const char *path) const {
  return path != nullptr && LittleFS.exists(path);
}

bool LittleFsStore::ReadBytes(const char *path, void *buffer,
                              size_t bufferSize) const {
  if (path == nullptr || buffer == nullptr || bufferSize == 0) {
    return false;
  }

  File file = LittleFS.open(path, FILE_READ);
  if (!file) {
    return false;
  }

  const size_t bytesRead =
      file.read(static_cast<uint8_t *>(buffer), bufferSize);
  file.close();
  return bytesRead == bufferSize;
}

bool LittleFsStore::ReadText(const char *path, char *buffer,
                             size_t bufferSize) const {
  if (path == nullptr || buffer == nullptr || bufferSize < 2) {
    return false;
  }

  File file = LittleFS.open(path, FILE_READ);
  if (!file) {
    return false;
  }

  const size_t bytesRead = file.readBytes(buffer, bufferSize - 1);
  buffer[bytesRead] = '\0';
  file.close();
  return true;
}

bool LittleFsStore::WriteBytesAtomic(const char *path, const void *data,
                                     size_t dataSize) {
  if (path == nullptr || data == nullptr || dataSize == 0) {
    return false;
  }

  char tempPath[64] = {};
  std::snprintf(tempPath, sizeof(tempPath), "%s.tmp", path);

  File file = LittleFS.open(tempPath, FILE_WRITE);
  if (!file) {
    return false;
  }

  const size_t written =
      file.write(static_cast<const uint8_t *>(data), dataSize);
  file.close();
  if (written != dataSize) {
    LittleFS.remove(tempPath);
    return false;
  }

  LittleFS.remove(path);
  return LittleFS.rename(tempPath, path);
}

bool LittleFsStore::WriteText(const char *path, const char *content) {
  if (path == nullptr || content == nullptr) {
    return false;
  }

  File file = LittleFS.open(path, FILE_WRITE);
  if (!file) {
    return false;
  }

  const size_t written = file.print(content);
  file.close();
  return written > 0;
}

}  // namespace storage
