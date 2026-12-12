#pragma once

#include <cstddef>
#include <cstdint>

#include "remotes/RemoteTypes.h"

namespace calls {

inline constexpr size_t kMaxAttendedCallHistory = 10;

enum class CallStatus : uint8_t {
  kIdle = 0,
  kActiveUnattended,
  kAttended,
  kCleared,
  kRecoveredAfterReboot,
};

enum class CallEventType : uint8_t {
  kNone = 0,
  kCreated,
  kRepeated,
  kAttended,
  kRecovered,
};

struct ActiveCallRecord {
  bool occupied = false;
  char callId[24]{};
  uint8_t remoteSlot = 0;
  uint32_t remoteId = 0;
  remotes::RemoteButtonType buttonType = remotes::RemoteButtonType::kUnknown;
  char remoteName[32]{};
  char bedId[16]{};
  CallStatus status = CallStatus::kIdle;
  uint32_t firstPressedAtMs = 0;
  uint32_t lastPressedAtMs = 0;
  uint16_t pressCount = 0;
  uint32_t attendedAtMs = 0;
  uint32_t responseDurationMs = 0;
  bool syncPending = false;
};

struct AttendedCallRecord {
  bool occupied = false;
  char callId[24]{};
  uint8_t remoteSlot = 0;
  uint32_t remoteId = 0;
  remotes::RemoteButtonType buttonType = remotes::RemoteButtonType::kUnknown;
  char remoteName[32]{};
  char bedId[16]{};
  uint32_t firstPressedAtMs = 0;
  uint32_t lastPressedAtMs = 0;
  uint32_t attendedAtMs = 0;
  uint32_t responseDurationMs = 0;
  uint16_t pressCount = 0;
};

struct CallEvent {
  CallEventType type = CallEventType::kNone;
  ActiveCallRecord call{};
};

}  // namespace calls
