// Nurse-call behaviour (0.2.0): press sessions and hold-to-attend, relay, overdue
// reminders and the wall clock. See PROJECT_PLAN.md section 4.
#include "app/AppController.h"

#include <Arduino.h>

#include <cstdio>
#include <cstring>

#include "esp_log.h"

namespace app {

namespace {

constexpr char kTag[] = "Nurse";
constexpr uint32_t kOverdueCheckMs = 1000;
constexpr uint32_t kConfirmBlinkMs = 2000;

}  // namespace

void AppController::PublishCallEvent(events::SystemEventType type,
                                     const calls::ActiveCallRecord &call,
                                     const char *message, uint32_t nowMs) {
  events::SystemEvent event{};
  event.type = type;
  event.uptimeMs = nowMs;
  event.epoch = time_.Epoch();
  event.callEpoch = call.createdEpoch;
  event.remoteSlot = call.remoteSlot;
  event.buttonType = static_cast<uint8_t>(call.buttonType);
  event.repeatCount = call.pressCount;
  event.activeCalls = static_cast<uint16_t>(callManager_.ActiveCount());
  std::snprintf(event.callId, sizeof(event.callId), "%s", call.callId);
  std::snprintf(event.remoteName, sizeof(event.remoteName), "%s", call.remoteName);
  std::snprintf(event.bedId, sizeof(event.bedId), "%s", call.bedId);
  std::snprintf(event.wardId, sizeof(event.wardId), "%s", call.wardId);
  std::snprintf(event.message, sizeof(event.message), "%s", message);
  PublishSystemEvent(event);
}

void AppController::HandleMappedPress(const remotes::RemoteRecord &remote,
                                      uint32_t gapMs, uint32_t nowMs) {
  if (press_.active && press_.slot == remote.slot &&
      nowMs - press_.lastMs <= press_.gapMs) {
    press_.lastMs = nowMs;            // still the same press (button held)
    CheckHold(nowMs);
    return;
  }
  if (press_.active) FinishPress(nowMs);

  press_ = {};
  press_.active = true;
  press_.slot = remote.slot;
  press_.startMs = nowMs;
  press_.lastMs = nowMs;
  press_.gapMs = gapMs;

  if (remote.type == remotes::RemoteButtonType::kCancel) {
    CancelCallsFor(remote, nowMs);   // never opens a call of its own
    press_.callExisted = false;
    return;
  }

  const calls::ActiveCallRecord *open = callManager_.FindBySlot(remote.slot);
  if (open != nullptr) {
    // Repeat or nurse holding to attend: decided when the button is let go.
    press_.callExisted = true;
    std::snprintf(press_.callId, sizeof(press_.callId), "%s", open->callId);
    return;
  }

  const auto created = callManager_.HandleRemotePress(remote, nowMs, time_.Epoch());
  if (created.type != calls::CallEventType::kCreated) {
    ESP_LOGW(kTag, "Could not open a call for slot %u (list full?)", remote.slot);
    return;
  }
  ESP_LOGI(kTag, "Call opened %s bed=%s ward=%s", created.call.callId,
           created.call.bedId, created.call.wardId);
  PublishCallEvent(events::SystemEventType::kCallActivated, created.call,
                   "New call", nowMs);
  relay_.Trigger(nurseSettings_.settings(), nowMs);
}

void AppController::CancelCallsFor(const remotes::RemoteRecord &remote, uint32_t nowMs) {
  // Same table / room / bed (bedId + wardId), or the other buttons of the same remote.
  char ids[calls::kMaxActiveCalls][24]{};
  size_t count = 0;
  const calls::ActiveCallRecord *records = callManager_.Records();
  for (size_t i = 0; i < calls::kMaxActiveCalls; ++i) {
    const auto &c = records[i];
    if (!c.occupied) continue;
    const bool samePlace = remote.bedId[0] != '\0' && !std::strcmp(c.bedId, remote.bedId) &&
                           !std::strcmp(c.wardId, remote.wardId);
    if (samePlace || c.remoteId == remote.remoteId) {
      std::snprintf(ids[count++], sizeof(ids[0]), "%s", c.callId);
    }
  }
  bool any = false;
  for (size_t i = 0; i < count; ++i) {
    any |= AttendCall(ids[i], calls::AttendMethod::kButton, "", nowMs).type ==
           calls::CallEventType::kAttended;
  }
  ESP_LOGI(kTag, "Cancel button %s: %u call(s) closed", remote.bedId, static_cast<unsigned>(count));
  if (any) confirmBlinkUntilMs_ = nowMs + kConfirmBlinkMs;
}

void AppController::CheckHold(uint32_t nowMs) {
  const uint8_t holdS = nurseSettings_.settings().holdAttendSeconds;
  if (!press_.active || !press_.callExisted || press_.attended || holdS == 0) return;
  if (nowMs - press_.startMs < static_cast<uint32_t>(holdS) * 1000UL) return;
  press_.attended = true;
  const auto result = AttendCall(press_.callId, calls::AttendMethod::kHold, "", nowMs);
  if (result.type == calls::CallEventType::kAttended) {
    confirmBlinkUntilMs_ = nowMs + kConfirmBlinkMs;
  }
}

void AppController::FinishPress(uint32_t nowMs) {
  if (press_.active && press_.callExisted && !press_.attended) {
    const remotes::RemoteRecord *remote =
        remoteService_.repository().FindBySlot(press_.slot);
    if (remote != nullptr && callManager_.FindBySlot(press_.slot) != nullptr) {
      const auto repeated = callManager_.HandleRemotePress(*remote, nowMs, time_.Epoch());
      if (repeated.type == calls::CallEventType::kRepeated) {
        ESP_LOGI(kTag, "Call repeated %s count=%u", repeated.call.callId,
                 repeated.call.pressCount);
        PublishCallEvent(events::SystemEventType::kCallRepeated, repeated.call,
                         "Pressed again", nowMs);
        if (nurseSettings_.settings().relayOnRepeat) {
          relay_.Trigger(nurseSettings_.settings(), nowMs);
        }
      }
    }
  }
  press_.active = false;
}

calls::CallEvent AppController::AttendCall(const char *callId,
                                           calls::AttendMethod method,
                                           const char *attendedBy,
                                           uint32_t nowMs) {
  const auto result = callManager_.AttendCall(callId, nowMs, time_.Epoch(),
                                              method, attendedBy);
  if (result.type != calls::CallEventType::kAttended) return result;

  events::SystemEvent event{};
  event.type = events::SystemEventType::kCallAttended;
  event.uptimeMs = nowMs;
  event.epoch = time_.Epoch();
  event.callEpoch = result.call.createdEpoch;
  event.responseSeconds = result.call.responseDurationMs / 1000UL;
  event.remoteSlot = result.call.remoteSlot;
  event.repeatCount = result.call.pressCount;
  event.activeCalls = static_cast<uint16_t>(callManager_.ActiveCount());
  event.attendMethod = calls::AttendMethodName(method);
  std::snprintf(event.attendedBy, sizeof(event.attendedBy), "%s",
                attendedBy != nullptr ? attendedBy : "");
  std::snprintf(event.callId, sizeof(event.callId), "%s", result.call.callId);
  std::snprintf(event.remoteName, sizeof(event.remoteName), "%s", result.call.remoteName);
  std::snprintf(event.bedId, sizeof(event.bedId), "%s", result.call.bedId);
  std::snprintf(event.wardId, sizeof(event.wardId), "%s", result.call.wardId);
  std::snprintf(event.message, sizeof(event.message), "Call attended (%s)",
                calls::AttendMethodName(method));
  ESP_LOGI(kTag, "Call attended %s by %s after %lu s", result.call.callId,
           calls::AttendMethodName(method),
           static_cast<unsigned long>(event.responseSeconds));
  PublishSystemEvent(event);

  if (callManager_.ActiveCount() == 0) relay_.Stop();
  return result;
}

void AppController::TickNurse(uint32_t nowMs) {
  time_.Tick(wifiManager_.IsStationConnected(), nowMs);
  if (time_.TakeJustSet()) {
    callManager_.BackfillEpoch(nowMs, time_.Epoch());
  }

  if (press_.active && nowMs - press_.lastMs > press_.gapMs) {
    FinishPress(nowMs);
  }

  if (nowMs - lastOverdueCheckMs_ >= kOverdueCheckMs) {
    lastOverdueCheckMs_ = nowMs;
    const auto &settings = nurseSettings_.settings();
    const uint32_t overdueMs = static_cast<uint32_t>(settings.overdueMinutes) * 60000UL;
    for (uint8_t guard = 0; guard < calls::kMaxActiveCalls; ++guard) {
      const calls::ActiveCallRecord *late = callManager_.NextNewlyOverdue(nowMs, overdueMs);
      if (late == nullptr) break;
      ESP_LOGW(kTag, "Call overdue %s bed=%s", late->callId, late->bedId);
      PublishCallEvent(events::SystemEventType::kCallOverdue, *late,
                       "Not attended yet", nowMs);
      if (settings.relayOnOverdue) relay_.Trigger(settings, nowMs);
    }
  }

  relay_.Tick(nurseSettings_.settings(), callManager_.ActiveCount(), nowMs);
}

}  // namespace app
