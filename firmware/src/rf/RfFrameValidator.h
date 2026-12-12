#pragma once

#include <cstdint>

#include "rf/RfTypes.h"

namespace rf {

class RfFrameValidator {
 public:
  explicit RfFrameValidator(const ValidationSettings &settings);
  ValidationResult PushFrame(const DecodedRfFrame &frame, uint32_t nowMs);
  void Reset();

 private:
  ValidationSettings settings_{};
  DecodedRfFrame candidate_{};
  DecodedRfFrame lastAccepted_{};
  uint32_t candidateStartedAtMs_ = 0;
  uint32_t lastAcceptedAtMs_ = 0;
  uint8_t candidateMatches_ = 0;
  bool hasCandidate_ = false;
  bool hasLastAccepted_ = false;
};

}  // namespace rf

