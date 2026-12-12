#pragma once

#include <cstdint>

namespace mqtt {

enum class CommandType : uint8_t {
  kNone = 0,
  kRefresh,
  kRestart,
  kStartLearning,
  kAttendCall,
  kOtaUpdate,
  kFactoryReset,
  kUnsupported = 255,
};

struct PendingCommand {
  CommandType type = CommandType::kNone;
  char payload[512]{};
  char correlationId[64]{};
  char requestedVersion[32]{};
  bool requiresAck = false;
};

}  // namespace mqtt

