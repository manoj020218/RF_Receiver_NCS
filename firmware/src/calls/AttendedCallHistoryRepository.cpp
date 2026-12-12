#include "calls/AttendedCallHistoryRepository.h"

namespace calls {

namespace {

constexpr char kAttendedCallHistoryPath[] = "/attended_calls.bin";

struct AttendedCallHistoryBlob {
  uint32_t version;
  AttendedCallRecord records[kMaxAttendedCallHistory];
};

}  // namespace

bool AttendedCallHistoryRepository::Load() {
  if (!store_.Exists(kAttendedCallHistoryPath)) {
    return true;
  }

  AttendedCallHistoryBlob blob{};
  if (!store_.ReadBytes(kAttendedCallHistoryPath, &blob, sizeof(blob)) ||
      blob.version != 1) {
    return false;
  }

  for (size_t index = 0; index < kMaxAttendedCallHistory; ++index) {
    records_[index] = blob.records[index];
  }
  return true;
}

bool AttendedCallHistoryRepository::Save() {
  AttendedCallHistoryBlob blob{1, {}};
  for (size_t index = 0; index < kMaxAttendedCallHistory; ++index) {
    blob.records[index] = records_[index];
  }
  return store_.WriteBytesAtomic(kAttendedCallHistoryPath, &blob, sizeof(blob));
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
