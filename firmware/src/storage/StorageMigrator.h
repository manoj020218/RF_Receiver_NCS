#pragma once

#include <cstdint>

#include "storage/NvsStore.h"

namespace storage {

struct MigrationResult {
  bool success;
  bool migrated;
  uint32_t storedVersion;
};

class StorageMigrator {
 public:
  explicit StorageMigrator(NvsStore &nvsStore);
  MigrationResult EnsureSchema(uint32_t targetVersion);

 private:
  NvsStore &nvsStore_;
};

}  // namespace storage

