#include "calls/CallRepository.h"

#include <Arduino.h>

#include <cstring>

namespace calls {

namespace {

constexpr char kCallStorePath[] = "/active_calls.bin";
constexpr uint32_t kCallStoreVersion = 3;   // 3: 32 calls, ward, epoch times (0.2.0)

struct CallStoreBlob {
  uint32_t version;
  ActiveCallRecord records[kMaxActiveCalls];
};

CallStoreBlob gBlob{};   // static: too big for the loop task stack

}  // namespace

bool CallRepository::Load() {
  if (!store_.Exists(kCallStorePath)) {
    return true;
  }

  gBlob = {};
  if (!store_.ReadBytes(kCallStorePath, &gBlob, sizeof(gBlob)) ||
      gBlob.version != kCallStoreVersion) {
    Serial.println("[calls] stored open calls are from another version: starting empty");
    return true;
  }
  for (size_t index = 0; index < kMaxActiveCalls; ++index) {
    records_[index] = gBlob.records[index];
  }
  return true;
}

bool CallRepository::Save() {
  gBlob.version = kCallStoreVersion;
  for (size_t index = 0; index < kMaxActiveCalls; ++index) {
    gBlob.records[index] = records_[index];
  }
  return store_.WriteBytesAtomic(kCallStorePath, &gBlob, sizeof(gBlob));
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
