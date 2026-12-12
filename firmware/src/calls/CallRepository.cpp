#include "calls/CallRepository.h"

#include <cstring>

namespace calls {

namespace {

constexpr char kCallStorePath[] = "/active_calls.bin";
constexpr uint32_t kCallStoreVersion = 2;
constexpr uint32_t kCallStoreVersionV1 = 1;

struct LegacyActiveCallRecordV1 {
  bool occupied = false;
  char callId[24]{};
  uint8_t remoteSlot = 0;
  uint32_t remoteId = 0;
  remotes::RemoteButtonType buttonType = remotes::RemoteButtonType::kUnknown;
  CallStatus status = CallStatus::kIdle;
  uint32_t firstPressedAtMs = 0;
  uint32_t lastPressedAtMs = 0;
  uint16_t pressCount = 0;
  uint32_t attendedAtMs = 0;
  uint32_t responseDurationMs = 0;
  bool syncPending = false;
};

struct CallStoreBlob {
  uint32_t version;
  ActiveCallRecord records[20];
};

struct LegacyCallStoreBlobV1 {
  uint32_t version;
  LegacyActiveCallRecordV1 records[20];
};

}  // namespace

bool CallRepository::Load() {
  if (!store_.Exists(kCallStorePath)) {
    return true;
  }

  CallStoreBlob blob{};
  if (store_.ReadBytes(kCallStorePath, &blob, sizeof(blob)) &&
      blob.version == kCallStoreVersion) {
    for (size_t index = 0; index < 20; ++index) {
      records_[index] = blob.records[index];
    }
    return true;
  }

  LegacyCallStoreBlobV1 legacy{};
  if (!store_.ReadBytes(kCallStorePath, &legacy, sizeof(legacy)) ||
      legacy.version != kCallStoreVersionV1) {
    return false;
  }

  for (size_t index = 0; index < 20; ++index) {
    records_[index].occupied = legacy.records[index].occupied;
    records_[index].remoteSlot = legacy.records[index].remoteSlot;
    records_[index].remoteId = legacy.records[index].remoteId;
    records_[index].buttonType = legacy.records[index].buttonType;
    records_[index].status = legacy.records[index].status;
    records_[index].firstPressedAtMs = legacy.records[index].firstPressedAtMs;
    records_[index].lastPressedAtMs = legacy.records[index].lastPressedAtMs;
    records_[index].pressCount = legacy.records[index].pressCount;
    records_[index].attendedAtMs = legacy.records[index].attendedAtMs;
    records_[index].responseDurationMs =
        legacy.records[index].responseDurationMs;
    records_[index].syncPending = legacy.records[index].syncPending;
    std::strncpy(records_[index].callId, legacy.records[index].callId,
                 sizeof(records_[index].callId) - 1);
  }
  return Save();
}

bool CallRepository::Save() {
  CallStoreBlob blob{kCallStoreVersion, {}};
  for (size_t index = 0; index < 20; ++index) {
    blob.records[index] = records_[index];
  }
  return store_.WriteBytesAtomic(kCallStorePath, &blob, sizeof(blob));
}

size_t CallRepository::ActiveCount() const {
  size_t count = 0;
  for (const auto &call : records_) {
    count += call.occupied ? 1U : 0U;
  }
  return count;
}

ActiveCallRecord *CallRepository::FindBySlot(uint8_t slot) {
  for (auto &call : records_) {
    if (call.occupied && call.remoteSlot == slot) {
      return &call;
    }
  }
  return nullptr;
}

ActiveCallRecord *CallRepository::FindByCallId(const char *callId) {
  for (auto &call : records_) {
    if (call.occupied && std::strcmp(call.callId, callId) == 0) {
      return &call;
    }
  }
  return nullptr;
}

const ActiveCallRecord *CallRepository::Records() const {
  return records_;
}

bool CallRepository::Upsert(const ActiveCallRecord &call) {
  for (auto &record : records_) {
    if (record.occupied && record.remoteSlot == call.remoteSlot) {
      record = call;
      return Save();
    }
  }

  for (auto &record : records_) {
    if (!record.occupied) {
      record = call;
      return Save();
    }
  }

  return false;
}

bool CallRepository::RemoveBySlot(uint8_t slot) {
  for (auto &call : records_) {
    if (call.occupied && call.remoteSlot == slot) {
      call = {};
      return Save();
    }
  }
  return false;
}

}  // namespace calls
