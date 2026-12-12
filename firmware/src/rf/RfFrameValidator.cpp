#include "rf/RfFrameValidator.h"

namespace rf {

RfFrameValidator::RfFrameValidator(const ValidationSettings &settings)
    : settings_(settings) {
}

ValidationResult RfFrameValidator::PushFrame(const DecodedRfFrame &frame,
                                             uint32_t nowMs) {
  ValidationResult result{};
  result.frame = frame;

  if (hasLastAccepted_ && frame.SameCode(lastAccepted_) &&
      nowMs - lastAcceptedAtMs_ < settings_.pressDebounceMs) {
    // Sliding window: a held button keeps sending, so one hold = one accepted
    // press followed by repeats (the hold-to-attend timer relies on this).
    lastAcceptedAtMs_ = nowMs;
    result.status = ValidationStatus::kRepeatedPress;
    return result;
  }

  const bool windowExpired =
      !hasCandidate_ ||
      nowMs - candidateStartedAtMs_ > settings_.validationWindowMs;
  if (windowExpired) {
    candidate_ = frame;
    candidateStartedAtMs_ = nowMs;
    candidateMatches_ = 1;
    hasCandidate_ = true;
    result.status = ValidationStatus::kCandidateStarted;
    result.matches = candidateMatches_;
    return result;
  }

  if (!frame.SameCode(candidate_)) {
    Reset();
    result.status = ValidationStatus::kConflictingFrame;
    return result;
  }

  ++candidateMatches_;
  result.matches = candidateMatches_;
  if (candidateMatches_ < settings_.minimumMatches) {
    result.status = ValidationStatus::kCandidateUpdated;
    return result;
  }

  lastAccepted_ = candidate_;
  lastAccepted_.repeatCount = candidateMatches_;
  lastAcceptedAtMs_ = nowMs;
  hasLastAccepted_ = true;

  result.status = ValidationStatus::kAccepted;
  result.frame = lastAccepted_;
  Reset();
  return result;
}

void RfFrameValidator::Reset() {
  hasCandidate_ = false;
  candidateMatches_ = 0;
  candidateStartedAtMs_ = 0;
}

}  // namespace rf

