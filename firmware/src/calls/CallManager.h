#pragma once

#include <cstdint>

#include "calls/AttendedCallHistoryRepository.h"
#include "calls/CallRepository.h"
#include "calls/CallStateMachine.h"

namespace calls {

class CallManager {
 public:
  bool Begin();
  /* A new press from a bed: opens a call, or counts a repeat on the open one. */
  CallEvent HandleRemotePress(const remotes::RemoteRecord &remote,
                              uint32_t nowMs, uint32_t epoch);
  CallEvent AttendCall(const char *callId, uint32_t nowMs, uint32_t epoch,
                       AttendMethod method, const char *attendedBy);
  /* Open calls not attended within overdueMs: marked overdue once and
   * returned one per call (nullptr when none is newly overdue). */
  const ActiveCallRecord *NextNewlyOverdue(uint32_t nowMs, uint32_t overdueMs);
  /* Clock got set after calls were opened: give them their real times. */
  void BackfillEpoch(uint32_t nowMs, uint32_t epochNow);
  const ActiveCallRecord *FindBySlot(uint8_t slot);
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
