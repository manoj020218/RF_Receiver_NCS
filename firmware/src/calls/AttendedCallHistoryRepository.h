#pragma once

#include <cstddef>

#include "calls/CallTypes.h"
#include "storage/LittleFsStore.h"

namespace calls {

class AttendedCallHistoryRepository {
 public:
  bool Load();
  bool Save();
  bool Append(const AttendedCallRecord &record);
  size_t Count() const;
  const AttendedCallRecord *Records() const;

 private:
  storage::LittleFsStore store_{};
  AttendedCallRecord records_[kMaxAttendedCallHistory]{};
};

}  // namespace calls
