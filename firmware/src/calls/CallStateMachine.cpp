#include "calls/CallStateMachine.h"

#include <cstdio>

namespace calls {

ActiveCallRecord CallStateMachine::Create(const remotes::RemoteRecord &remote,
                                          uint32_t nowMs, uint32_t sequence) {
  ActiveCallRecord call{};
  call.occupied = true;
  call.remoteSlot = remote.slot;
  call.remoteId = remote.remoteId;
  call.buttonType = remote.type;
  std::snprintf(call.remoteName, sizeof(call.remoteName), "%s", remote.name);
  std::snprintf(call.bedId, sizeof(call.bedId), "%s", remote.bedId);
  call.status = CallStatus::kActiveUnattended;
  call.firstPressedAtMs = nowMs;
  call.lastPressedAtMs = nowMs;
  call.pressCount = 1;
  call.syncPending = true;
  std::snprintf(call.callId, sizeof(call.callId), "CALL-%02u-%08lu", remote.slot,
                static_cast<unsigned long>(sequence));
  return call;
}

void CallStateMachine::MarkRecovered(ActiveCallRecord &call) {
  if (call.occupied) {
    call.status = CallStatus::kRecoveredAfterReboot;
  }
}

void CallStateMachine::ApplyRepeat(ActiveCallRecord &call, uint32_t nowMs) {
  call.status = CallStatus::kActiveUnattended;
  call.lastPressedAtMs = nowMs;
  ++call.pressCount;
  call.syncPending = true;
}

void CallStateMachine::Attend(ActiveCallRecord &call, uint32_t nowMs) {
  call.status = CallStatus::kAttended;
  call.attendedAtMs = nowMs;
  call.responseDurationMs = nowMs - call.firstPressedAtMs;
  call.syncPending = true;
}

}  // namespace calls
