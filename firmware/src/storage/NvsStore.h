#pragma once

#include <cstddef>
#include <cstdint>

namespace storage {

class NvsStore {
 public:
  bool ReadU32(const char *nameSpace, const char *key, uint32_t &value) const;
  bool WriteU32(const char *nameSpace, const char *key, uint32_t value);
  bool ReadBytes(const char *nameSpace, const char *key, void *value,
                 size_t valueSize) const;
  bool WriteBytes(const char *nameSpace, const char *key, const void *value,
                  size_t valueSize);
  bool ReadString(const char *nameSpace, const char *key, char *value,
                  size_t valueSize) const;
  bool WriteString(const char *nameSpace, const char *key, const char *value);
  bool Remove(const char *nameSpace, const char *key);
};

}  // namespace storage
