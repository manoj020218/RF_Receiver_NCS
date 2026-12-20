#include "calls/CallManager.h"

#include <cstdio>

namespace calls {

namespace {
// "CALL-01-00000042" -> 42 (0 if the ID has another shape).
uint32_t SequenceOf(const char *callId) {
  unsigned slot = 0;
  unsigned long seq = 0;
  if (std::sscanf(callId, "CALL-%u-%lu", &slot, &seq) != 2) return 0;
  return static_cast<uint32_t>(seq);
}
}  // namespace

bool CallManager::Begin() {
  if (!repository_.Load() || !attendedHistory_.Load()) {
    return false;
  }

  const ActiveCallRecord *records = repository_.Records();
  for (size_t index = 0; index < kMaxActiveCalls; ++index) {
    if (records[index].occupied) {
      ActiveCallRecord updated = records[index];
      CallStateMachine::MarkRecovered(updated);
      // millis() restarted: count the call's age from now on.
      updated.firstPressedAtMs = 0;
      updated.lastPressedAtMs = 0;
      repository_.Upsert(updated);
      const uint32_t seq = SequenceOf(updated.callId);
      if (seq >= nextSequence_) nextSequence_ = seq + 1;
    }
  }
  // Continue after the highest saved call number, so a reboot never reuses a call ID
  // that is still in the history (bench 2026-12-20: CALL-01-00000002 came back).
  const AttendedCallRecord *history = attendedHistory_.Records();
  for (size_t index = 0; index < kMaxAttendedCallHistory; ++index) {
    if (!history[index].occupied) continue;
    const uint32_t seq = SequenceOf(history[index].callId);
    if (seq >= nextSequence_) nextSequence_ = seq + 1;
  }
  return true;
}

CallEvent CallManager::HandleRemotePress(const remotes::RemoteRecord &remote,
                                         uint32_t nowMs, uint32_t epoch) {
  ActiveCallRecord *active = repository_.FindBySlot(remote.slot);
  if (active != nullptr) {
    CallStateMachine::ApplyRepeat(*active, nowMs, epoch);
    repository_.Upsert(*active);
    return {CallEventType::kRepeated, *active};
  }

  const ActiveCallRecord created =
      CallStateMachine::Create(remote, nowMs, epoch, nextSequence_++);
  if (!repository_.Upsert(created)) {
    return {};
  }
  return {CallEventType::kCreated, created};
}

CallEvent CallManager::AttendCall(const char *callId, uint32_t nowMs,
                                  uint32_t epoch, AttendMethod method,
                                  const char *attendedBy) {
  ActiveCallRecord *active = repository_.FindByCallId(callId);
  if (active == nullptr) {
    return {};
  }

  CallStateMachine::Attend(*active, nowMs);
  ActiveCallRecord attended = *active;
  repository_.RemoveBySlot(attended.remoteSlot);
  AttendedCallRecord history{};
  history.occupied = true;
  history.remoteSlot = attended.remoteSlot;
  history.remoteId = attended.remoteId;
  history.buttonType = attended.buttonType;
  history.firstPressedAtMs = attended.firstPressedAtMs;
  history.lastPressedAtMs = attended.lastPressedAtMs;
  history.attendedAtMs = attended.attendedAtMs;
  history.responseDurationMs = attended.responseDurationMs;
  history.createdEpoch = attended.createdEpoch;
  history.attendedEpoch = epoch;
  if (epoch != 0 && attended.createdEpoch != 0 && epoch >= attended.createdEpoch) {
    // Survives a reboot in between, unlike the millis() difference.
    history.responseDurationMs = (epoch - attended.createdEpoch) * 1000UL;
    attended.responseDurationMs = history.responseDurationMs;
  }
  history.pressCount = attended.pressCount;
  history.overdue = attended.overdue;
  history.method = method;
  std::snprintf(history.attendedBy, sizeof(history.attendedBy), "%s",
                attendedBy != nullptr ? attendedBy : "");
  std::snprintf(history.callId, sizeof(history.callId), "%s", attended.callId);
  std::snprintf(history.remoteName, sizeof(history.remoteName), "%s",
                attended.remoteName);
  std::snprintf(history.bedId, sizeof(history.bedId), "%s", attended.bedId);
  std::snprintf(history.wardId, sizeof(history.wardId), "%s", attended.wardId);
  attendedHistory_.Append(history);
  return {CallEventType::kAttended, attended};
}

const ActiveCallRecord *CallManager::NextNewlyOverdue(uint32_t nowMs,
                                                      uint32_t overdueMs) {
  if (overdueMs == 0) return nullptr;
  const ActiveCallRecord *records = repository_.Records();
  for (size_t index = 0; index < kMaxActiveCalls; ++index) {
    const ActiveCallRecord &call = records[index];
    if (!call.occupied || call.overdue) continue;
    if (nowMs - call.firstPressedAtMs < overdueMs) continue;
    ActiveCallRecord updated = call;
    updated.overdue = true;
    repository_.Upsert(updated);
    return repository_.FindBySlot(updated.remoteSlot);
  }
  return nullptr;
}

void CallManager::BackfillEpoch(uint32_t nowMs, uint32_t epochNow) {
  const ActiveCallRecord *records = repository_.Records();
  for (size_t index = 0; index < kMaxActiveCalls; ++index) {
    const ActiveCallRecord &call = records[index];
    if (!call.occupied || call.createdEpoch != 0) continue;
    ActiveCallRecord updated = call;
    updated.createdEpoch = epochNow - (nowMs - call.firstPressedAtMs) / 1000UL;
    updated.lastPressedEpoch = epochNow - (nowMs - call.lastPressedAtMs) / 1000UL;
    repository_.Upsert(updated);
  }
}

const ActiveCallRecord *CallManager::FindBySlot(uint8_t slot) {
  return repository_.FindBySlot(slot);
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
