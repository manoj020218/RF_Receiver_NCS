#pragma once

#include <cstddef>

#include "calls/CallTypes.h"
#include "storage/LittleFsStore.h"

namespace calls {

class CallRepository {
 public:
  bool Load();
  bool Save();
  size_t ActiveCount() const;
  ActiveCallRecord *FindBySlot(uint8_t slot);
  ActiveCallRecord *FindByCallId(const char *callId);
  const ActiveCallRecord *Records() const;
  bool Upsert(const ActiveCallRecord &call);
  bool RemoveBySlot(uint8_t slot);

 private:
  storage::LittleFsStore store_{};
  ActiveCallRecord records_[kMaxActiveCalls]{};
};

}  // namespace calls
