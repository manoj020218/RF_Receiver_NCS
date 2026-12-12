#include "calls/CallManager.h"

#include <cstdio>

namespace calls {

bool CallManager::Begin() {
  if (!repository_.Load() || !attendedHistory_.Load()) {
    return false;
  }

  const ActiveCallRecord *records = repository_.Records();
  for (size_t index = 0; index < 20; ++index) {
    if (records[index].occupied) {
      ActiveCallRecord updated = records[index];
      CallStateMachine::MarkRecovered(updated);
      repository_.Upsert(updated);
      ++nextSequence_;
    }
  }
  return true;
}

CallEvent CallManager::HandleRemotePress(const remotes::RemoteRecord &remote,
                                         uint32_t nowMs) {
  ActiveCallRecord *active = repository_.FindBySlot(remote.slot);
  if (active != nullptr) {
    CallStateMachine::ApplyRepeat(*active, nowMs);
    repository_.Upsert(*active);
    return {CallEventType::kRepeated, *active};
  }

  const ActiveCallRecord created =
      CallStateMachine::Create(remote, nowMs, nextSequence_++);
  if (!repository_.Upsert(created)) {
    return {};
  }
  return {CallEventType::kCreated, created};
}

CallEvent CallManager::AttendCall(const char *callId, uint32_t nowMs) {
  ActiveCallRecord *active = repository_.FindByCallId(callId);
  if (active == nullptr) {
    return {};
  }

  CallStateMachine::Attend(*active, nowMs);
  ActiveCallRecord attended = *active;
  repository_.RemoveBySlot(active->remoteSlot);
  AttendedCallRecord history{};
  history.occupied = true;
  history.remoteSlot = attended.remoteSlot;
  history.remoteId = attended.remoteId;
  history.buttonType = attended.buttonType;
  history.firstPressedAtMs = attended.firstPressedAtMs;
  history.lastPressedAtMs = attended.lastPressedAtMs;
  history.attendedAtMs = attended.attendedAtMs;
  history.responseDurationMs = attended.responseDurationMs;
  history.pressCount = attended.pressCount;
  std::snprintf(history.callId, sizeof(history.callId), "%s", attended.callId);
  std::snprintf(history.remoteName, sizeof(history.remoteName), "%s",
                attended.remoteName);
  std::snprintf(history.bedId, sizeof(history.bedId), "%s", attended.bedId);
  attendedHistory_.Append(history);
  return {CallEventType::kAttended, attended};
}

size_t CallManager::ActiveCount() const {
  return repository_.ActiveCount();
}

const ActiveCallRecord *CallManager::Records() const {
  return repository_.Records();
}

size_t CallManager::AttendedHistoryCount() const {
  return attendedHistory_.Count();
}

const AttendedCallRecord *CallManager::AttendedRecords() const {
  return attendedHistory_.Records();
}

}  // namespace calls
