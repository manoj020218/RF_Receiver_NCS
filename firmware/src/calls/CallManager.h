#pragma once

#include <cstdint>

#include "calls/AttendedCallHistoryRepository.h"
#include "calls/CallRepository.h"
#include "calls/CallStateMachine.h"

namespace calls {

class CallManager {
 public:
  bool Begin();
  CallEvent HandleRemotePress(const remotes::RemoteRecord &remote,
                              uint32_t nowMs);
  CallEvent AttendCall(const char *callId, uint32_t nowMs);
  size_t ActiveCount() const;
  const ActiveCallRecord *Records() const;
  size_t AttendedHistoryCount() const;
  const AttendedCallRecord *AttendedRecords() const;

 private:
  CallRepository repository_{};
  AttendedCallHistoryRepository attendedHistory_{};
  uint32_t nextSequence_ = 1;
};

}  // namespace calls
