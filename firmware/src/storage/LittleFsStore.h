#pragma once

#include <cstddef>

namespace storage {

class LittleFsStore {
 public:
  bool Begin(bool formatOnFail);
  bool Exists(const char *path) const;
  bool ReadBytes(const char *path, void *buffer, size_t bufferSize) const;
  bool ReadText(const char *path, char *buffer, size_t bufferSize) const;
  bool WriteBytesAtomic(const char *path, const void *data, size_t dataSize);
  bool WriteText(const char *path, const char *content);
};

}  // namespace storage
