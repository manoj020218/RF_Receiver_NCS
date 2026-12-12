#include "storage/StorageMigrator.h"

#include "storage/StorageKeys.h"

namespace storage {

StorageMigrator::StorageMigrator(NvsStore &nvsStore) : nvsStore_(nvsStore) {
}

MigrationResult StorageMigrator::EnsureSchema(uint32_t targetVersion) {
  MigrationResult result{false, false, 0};
  uint32_t storedVersion = 0;

  if (!nvsStore_.ReadU32(keys::kSystemNamespace, keys::kSchemaVersion,
                         storedVersion)) {
    result.success = nvsStore_.WriteU32(keys::kSystemNamespace,
                                        keys::kSchemaVersion, targetVersion);
    result.migrated = result.success;
    result.storedVersion = targetVersion;
    return result;
  }

  result.storedVersion = storedVersion;
  if (storedVersion == targetVersion) {
    result.success = true;
    return result;
  }

  if (storedVersion > targetVersion) {
    return result;
  }

  result.success = nvsStore_.WriteU32(keys::kSystemNamespace,
                                      keys::kSchemaVersion, targetVersion);
  result.migrated = result.success;
  result.storedVersion = targetVersion;
  return result;
}

}  // namespace storage

