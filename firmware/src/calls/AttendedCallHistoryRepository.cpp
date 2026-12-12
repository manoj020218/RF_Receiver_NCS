#include "calls/AttendedCallHistoryRepository.h"

#include <Arduino.h>

namespace calls {

namespace {

constexpr char kAttendedCallHistoryPath[] = "/attended_calls.bin";
constexpr uint32_t kHistoryVersion = 2;   // 2: 50 entries, ward, epoch, method (0.2.0)

struct AttendedCallHistoryBlob {
  uint32_t version;
  AttendedCallRecord records[kMaxAttendedCallHistory];
};

AttendedCallHistoryBlob gBlob{};   // static: too big for the loop task stack

}  // namespace

bool AttendedCallHistoryRepository::Load() {
  if (!store_.Exists(kAttendedCallHistoryPath)) {
    return true;
  }

  gBlob = {};
  if (!store_.ReadBytes(kAttendedCallHistoryPath, &gBlob, sizeof(gBlob)) ||
      gBlob.version != kHistoryVersion) {
    Serial.println("[calls] stored history is from another version: starting empty");
    return true;
  }

  for (size_t index = 0; index < kMaxAttendedCallHistory; ++index) {
    records_[index] = gBlob.records[index];
  }
  return true;
}

bool AttendedCallHistoryRepository::Save() {
  gBlob.version = kHistoryVersion;
  for (size_t index = 0; index < kMaxAttendedCallHistory; ++index) {
    gBlob.records[index] = records_[index];
  }
  return store_.WriteBytesAtomic(kAttendedCallHistoryPath, &gBlob, sizeof(gBlob));
}

bool AttendedCallHistoryRepository::Append(const AttendedCallRecord &record) {
  for (size_t index = kMaxAttendedCallHistory - 1; index > 0; --index) {
    records_[index] = records_[index - 1];
  }
  records_[0] = record;
  records_[0].occupied = true;
  return Save();
}

size_t AttendedCallHistoryRepository::Count() const {
  size_t count = 0;
  for (const auto &record : records_) {
    count += record.occupied ? 1U : 0U;
  }
  return count;
}

const AttendedCallRecord *AttendedCallHistoryRepository::Records() const {
  return records_;
}

}  // namespace calls
