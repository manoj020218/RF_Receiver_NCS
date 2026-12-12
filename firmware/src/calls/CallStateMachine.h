#pragma once

#include <cstdint>

#include "calls/CallTypes.h"
#include "remotes/RemoteTypes.h"

namespace calls {

class CallStateMachine {
 public:
  static ActiveCallRecord Create(const remotes::RemoteRecord &remote,
                                 uint32_t nowMs, uint32_t epoch,
                                 uint32_t sequence);
  static void MarkRecovered(ActiveCallRecord &call);
  static void ApplyRepeat(ActiveCallRecord &call, uint32_t nowMs,
                          uint32_t epoch);
  static void Attend(ActiveCallRecord &call, uint32_t nowMs);
};

}  // namespace calls
