#include "remotes/RemoteService.h"

#include <cstdio>

#include "config/Defaults.h"

namespace remotes {

bool RemoteService::Begin() {
  return repository_.Load() && rfProfileRepository_.Load();
}

RemoteEvent RemoteService::Tick(uint32_t nowMs) {
  if (learningActive_ && nowMs > learningExpiresAtMs_) {
    learningActive_ = false;
    candidateReady_ = false;
    return {RemoteEventType::kLearningTimeout};
  }
  return {};
}

RemoteEvent RemoteService::ProcessReceiverEvent(const rf::ReceiverEvent &event,
                                                uint32_t nowMs) {
  if (event.type == rf::ReceiverEventType::kAccepted) {
    return ProcessAcceptedFrame(event.frame, nowMs);
  }

  if (event.type != rf::ReceiverEventType::kDecodeFailed) {
    return {};
  }

  const rf::RfProfileRecord *profile = rfProfileRepository_.FindByEvent(event);
  if (profile == nullptr) {
    return {};
  }

  if (lastMatchedProfileSlot_ == profile->slot &&
      nowMs - lastMatchedProfileAtMs_ < config::kRfPressDebounceMs) {
    return {};
  }

  lastMatchedProfileSlot_ = profile->slot;
  lastMatchedProfileAtMs_ = nowMs;
  return BuildMappedProfileEvent(*profile, nowMs);
}

RemoteEvent RemoteService::ProcessAcceptedFrame(const rf::DecodedRfFrame &frame,
                                                uint32_t nowMs) {
  RemoteEvent event{};
  event.frame = frame;

  RemoteRecord *mapped = repository_.FindByFrameMutable(frame);
  if (mapped != nullptr) {
    mapped->lastSeenAtMs = nowMs;
    ++mapped->pressCountLifetime;
    event.type = RemoteEventType::kMappedRemote;
    event.remote = *mapped;
    return event;
  }

  if (!learningActive_) {
    event.type = RemoteEventType::kUnknownRemote;
    return event;
  }

  if (candidateReady_ && !learningCandidate_.SameCode(frame)) {
    learningActive_ = false;
    candidateReady_ = false;
    event.type = RemoteEventType::kLearningConflict;
    return event;
  }

  learningCandidate_ = frame;
  candidateReady_ = true;
  learningActive_ = false;
  learningExpiresAtMs_ = 0;
  event.type = RemoteEventType::kLearningCandidate;
  return event;
}

RemoteEvent RemoteService::StartLearning(uint32_t nowMs, uint32_t durationMs) {
  if (repository_.FindFreeSlot() == 0) {
    return {RemoteEventType::kLearningCapacityFull};
  }

  learningActive_ = true;
  candidateReady_ = false;
  learningExpiresAtMs_ = nowMs + durationMs;
  return {};
}

bool RemoteService::FreezeLearningCandidate() {
  if (!candidateReady_) {
    return false;
  }

  learningActive_ = false;
  learningExpiresAtMs_ = 0;
  return true;
}

RemoteEvent RemoteService::CompleteLearning(const RemoteMetadata &metadata,
                                            uint32_t nowMs) {
  RemoteEvent event{};
  if (!candidateReady_) {
    return event;
  }

  if (repository_.FindByFrame(learningCandidate_) != nullptr) {
    learningActive_ = false;
    candidateReady_ = false;
    event.type = RemoteEventType::kLearningDuplicate;
    return event;
  }

  const uint8_t slot = repository_.FindFreeSlot();
  if (slot == 0) {
    event.type = RemoteEventType::kLearningCapacityFull;
    return event;
  }

  RemoteRecord record{};
  record.slot = slot;
  record.remoteId = learningCandidate_.remoteId;
  record.buttonCode = learningCandidate_.buttonCode;
  record.rawCode = learningCandidate_.rawCode;
  record.type = metadata.type;
  record.enabled = true;
  record.createdAtMs = nowMs;
  record.updatedAtMs = nowMs;
  record.lastSeenAtMs = nowMs;
  record.pressCountLifetime = 0;
  CopyText(record.name, sizeof(record.name), metadata.name);
  CopyText(record.siteId, sizeof(record.siteId), metadata.siteId);
  CopyText(record.wardId, sizeof(record.wardId), metadata.wardId);
  CopyText(record.roomId, sizeof(record.roomId), metadata.roomId);
  CopyText(record.bedId, sizeof(record.bedId), metadata.bedId);

  if (!repository_.Upsert(record)) {
    event.type = RemoteEventType::kLearningDuplicate;
    return event;
  }

  learningActive_ = false;
  candidateReady_ = false;
  event.type = RemoteEventType::kLearningSaved;
  event.frame = learningCandidate_;
  event.remote = record;
  return event;
}

bool RemoteService::IsLearningActive() const { return learningActive_; }

bool RemoteService::IsLearningCandidateReady() const { return candidateReady_; }

uint32_t RemoteService::LearningRemainingMs(uint32_t nowMs) const {
  if (!learningActive_ || nowMs >= learningExpiresAtMs_) {
    return 0;
  }
  return learningExpiresAtMs_ - nowMs;
}

const rf::DecodedRfFrame &RemoteService::LearningCandidate() const {
  return learningCandidate_;
}

const RemoteRepository &RemoteService::repository() const {
  return repository_;
}

const rf::RfProfileRepository &RemoteService::rf_profiles() const {
  return rfProfileRepository_;
}

rf::RfProfileSaveResult RemoteService::SaveRfProfile(
    const rf::ReceiverEvent &event, const rf::RfProfileMetadata &metadata,
    uint32_t nowMs) {
  return rfProfileRepository_.SaveCapture(event, metadata, nowMs);
}

RemoteEvent RemoteService::BuildMappedProfileEvent(
    const rf::RfProfileRecord &profile, uint32_t nowMs) {
  RemoteEvent event{};
  event.type = RemoteEventType::kMappedRemote;
  event.remote.slot = rf::ProfileSlotToRemoteSlot(profile.slot);
  event.remote.remoteId = profile.remoteId;
  event.remote.buttonCode = profile.buttonCode;
  event.remote.rawCode = profile.rawCode;
  event.remote.type =
      static_cast<RemoteButtonType>(profile.remoteButtonType);
  event.remote.enabled = profile.enabled;
  event.remote.createdAtMs = profile.createdAtMs;
  event.remote.updatedAtMs = nowMs;
  event.remote.lastSeenAtMs = nowMs;
  CopyText(event.remote.name, sizeof(event.remote.name), profile.name);
  CopyText(event.remote.siteId, sizeof(event.remote.siteId), profile.siteId);
  CopyText(event.remote.wardId, sizeof(event.remote.wardId), profile.wardId);
  CopyText(event.remote.roomId, sizeof(event.remote.roomId), profile.roomId);
  CopyText(event.remote.bedId, sizeof(event.remote.bedId), profile.bedId);
  return event;
}

bool RemoteService::UpdateRemote(uint8_t slot, const RemoteMetadata &metadata,
                                 uint32_t nowMs) {
  const RemoteRecord *existing = repository_.FindBySlot(slot);
  if (existing == nullptr) return false;
  RemoteRecord record = *existing;
  CopyText(record.name, sizeof(record.name), metadata.name);
  CopyText(record.wardId, sizeof(record.wardId), metadata.wardId);
  CopyText(record.roomId, sizeof(record.roomId), metadata.roomId);
  CopyText(record.bedId, sizeof(record.bedId), metadata.bedId);
  if (metadata.type != RemoteButtonType::kUnknown) record.type = metadata.type;
  record.updatedAtMs = nowMs;
  return repository_.Upsert(record);
}

bool RemoteService::RemoveRemote(uint8_t slot) {
  if (repository_.FindBySlot(slot) == nullptr) return false;
  return repository_.Remove(slot);
}

void RemoteService::CopyText(char *destination, size_t size,
                             const char *source) {
  std::snprintf(destination, size, "%s", source == nullptr ? "" : source);
}

}  // namespace remotes
