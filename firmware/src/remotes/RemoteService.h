#pragma once

#include <cstdint>

#include "rf/RfProfileRepository.h"
#include "remotes/RemoteRepository.h"

namespace remotes {

class RemoteService {
 public:
  bool Begin();
  RemoteEvent Tick(uint32_t nowMs);
  RemoteEvent ProcessReceiverEvent(const rf::ReceiverEvent &event,
                                   uint32_t nowMs);
  RemoteEvent ProcessAcceptedFrame(const rf::DecodedRfFrame &frame,
                                   uint32_t nowMs);
  RemoteEvent StartLearning(uint32_t nowMs, uint32_t durationMs);
  bool FreezeLearningCandidate();
  RemoteEvent CompleteLearning(const RemoteMetadata &metadata, uint32_t nowMs);
  /* Change a learned remote's bed / ward / name / type (the app's bed list). */
  bool UpdateRemote(uint8_t slot, const RemoteMetadata &metadata, uint32_t nowMs);
  bool RemoveRemote(uint8_t slot);
  bool IsLearningActive() const;
  bool IsLearningCandidateReady() const;
  uint32_t LearningRemainingMs(uint32_t nowMs) const;
  const rf::DecodedRfFrame &LearningCandidate() const;
  const RemoteRepository &repository() const;
  const rf::RfProfileRepository &rf_profiles() const;
  rf::RfProfileSaveResult SaveRfProfile(const rf::ReceiverEvent &event,
                                        const rf::RfProfileMetadata &metadata,
                                        uint32_t nowMs);

 private:
  RemoteEvent BuildMappedProfileEvent(const rf::RfProfileRecord &profile,
                                      uint32_t nowMs);
  void CopyText(char *destination, size_t size, const char *source);

  RemoteRepository repository_{};
  rf::RfProfileRepository rfProfileRepository_{};
  rf::DecodedRfFrame learningCandidate_{};
  uint8_t lastMatchedProfileSlot_ = 0;
  uint32_t lastMatchedProfileAtMs_ = 0;
  uint32_t learningExpiresAtMs_ = 0;
  bool learningActive_ = false;
  bool candidateReady_ = false;
};

}  // namespace remotes
