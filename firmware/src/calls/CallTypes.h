#pragma once

#include <cstddef>
#include <cstdint>

#include "remotes/RemoteTypes.h"

namespace calls {

/* One open call per bed, so as many as there are remotes. */
inline constexpr size_t kMaxActiveCalls = remotes::kMaxRemotes;
inline constexpr size_t kMaxAttendedCallHistory = 50;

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

/* How a call was closed. */
enum class AttendMethod : uint8_t {
  kUnknown = 0,
  kHold,       // nurse held the bed button (default 10 s)
  kApp,        // phone app
  kWeb,        // receiver's web page
  kRemote,     // MQTT command (Jenix One / VPS)
  kButton,     // a Cancel button at the bed / table / room (0.3.0)
};

const char *AttendMethodName(AttendMethod method);

/* Times: *Ms = millis() on this boot (for ages and response time),
 * *Epoch = UTC seconds, 0 when the receiver's clock was not set yet. */
struct ActiveCallRecord {
  bool occupied = false;
  char callId[24]{};
  uint8_t remoteSlot = 0;
  uint32_t remoteId = 0;
  remotes::RemoteButtonType buttonType = remotes::RemoteButtonType::kUnknown;
  char remoteName[32]{};
  char bedId[16]{};
  char wardId[16]{};
  CallStatus status = CallStatus::kIdle;
  uint32_t firstPressedAtMs = 0;
  uint32_t lastPressedAtMs = 0;
  uint32_t createdEpoch = 0;
  uint32_t lastPressedEpoch = 0;
  uint16_t pressCount = 0;
  uint32_t attendedAtMs = 0;
  uint32_t responseDurationMs = 0;
  bool overdue = false;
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
  char wardId[16]{};
  uint32_t firstPressedAtMs = 0;
  uint32_t lastPressedAtMs = 0;
  uint32_t attendedAtMs = 0;
  uint32_t responseDurationMs = 0;
  uint32_t createdEpoch = 0;
  uint32_t attendedEpoch = 0;
  uint16_t pressCount = 0;
  bool overdue = false;
  AttendMethod method = AttendMethod::kUnknown;
  char attendedBy[24]{};
};

struct CallEvent {
  CallEventType type = CallEventType::kNone;
  ActiveCallRecord call{};
};

}  // namespace calls
