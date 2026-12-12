#include "rf/RfProfileRepository.h"

#include <LittleFS.h>

#include <cstdio>
#include <cstring>

namespace rf {

namespace {

constexpr char kRfProfileStorePath[] = "/rf_profiles.bin";
constexpr uint32_t kRfProfileStoreVersion = 2;
constexpr uint32_t kRfProfileStoreVersionV1 = 1;
constexpr char kSignatureDigits[] = "0123456789ABCDEF";

struct RfProfileStoreHeader {
  uint32_t version;
};

struct LegacyRfProfileRecordV1 {
  uint8_t slot = 0;
  RfProfileKind kind = RfProfileKind::kUnknownRaw;
  RfProtocol protocol = RfProtocol::kUnknown;
  RfDecodeStatus decodeStatus = RfDecodeStatus::kEmptyFrame;
  uint32_t rawCode = 0;
  uint32_t remoteId = 0;
  uint8_t buttonCode = 0;
  uint8_t bitLength = 0;
  uint16_t pulseLengthUs = 0;
  uint16_t shortestPulseUs = 0;
  uint16_t pulseCount = 0;
  bool startedHigh = false;
  char name[32]{};
  char notes[64]{};
  char signature[kRfProfileSignatureLength]{};
  uint32_t createdAtMs = 0;
  uint32_t lastSeenAtMs = 0;
  uint16_t pulses[kMaxCapturedPulses]{};
};

}  // namespace

bool RfProfileRepository::Load() {
  if (!LittleFS.exists(kRfProfileStorePath)) {
    return true;
  }

  File file = LittleFS.open(kRfProfileStorePath, FILE_READ);
  if (!file) {
    return false;
  }

  RfProfileStoreHeader header{};
  const size_t headerRead =
      file.read(reinterpret_cast<uint8_t *>(&header), sizeof(header));
  if (headerRead != sizeof(header)) {
    file.close();
    return false;
  }

  if (header.version == kRfProfileStoreVersion) {
    const size_t expectedSize =
        sizeof(RfProfileStoreHeader) + sizeof(records_);
    if (file.size() != expectedSize) {
      file.close();
      return false;
    }

    const size_t recordsRead =
        file.read(reinterpret_cast<uint8_t *>(records_), sizeof(records_));
    file.close();
    return recordsRead == sizeof(records_);
  }

  if (header.version == kRfProfileStoreVersionV1) {
    const size_t expectedSize =
        sizeof(RfProfileStoreHeader) +
        sizeof(LegacyRfProfileRecordV1) * kMaxRfProfiles;
    if (file.size() != expectedSize) {
      file.close();
      return false;
    }

    for (size_t index = 0; index < kMaxRfProfiles; ++index) {
      LegacyRfProfileRecordV1 legacy{};
      const size_t bytesRead =
          file.read(reinterpret_cast<uint8_t *>(&legacy), sizeof(legacy));
      if (bytesRead != sizeof(legacy)) {
        file.close();
        return false;
      }

      auto &record = records_[index];
      record.slot = legacy.slot;
      record.kind = legacy.kind;
      record.protocol = legacy.protocol;
      record.decodeStatus = legacy.decodeStatus;
      record.rawCode = legacy.rawCode;
      record.remoteId = legacy.remoteId;
      record.buttonCode = legacy.buttonCode;
      record.bitLength = legacy.bitLength;
      record.pulseLengthUs = legacy.pulseLengthUs;
      record.shortestPulseUs = legacy.shortestPulseUs;
      record.pulseCount = legacy.pulseCount;
      record.startedHigh = legacy.startedHigh;
      std::snprintf(record.name, sizeof(record.name), "%s", legacy.name);
      std::snprintf(record.notes, sizeof(record.notes), "%s", legacy.notes);
      record.remoteButtonType = 0;
      record.enabled = true;
      std::snprintf(record.signature, sizeof(record.signature), "%s",
                    legacy.signature);
      record.createdAtMs = legacy.createdAtMs;
      record.lastSeenAtMs = legacy.lastSeenAtMs;
      for (size_t pulseIndex = 0; pulseIndex < kMaxCapturedPulses; ++pulseIndex) {
        record.pulses[pulseIndex] = legacy.pulses[pulseIndex];
      }
    }

    file.close();
    Save();
    return true;
  }

  file.close();
  return false;
}

size_t RfProfileRepository::Count() const {
  size_t count = 0;
  for (const auto &record : records_) {
    count += record.slot != 0 ? 1U : 0U;
  }
  return count;
}

uint8_t RfProfileRepository::FindFreeSlot() const {
  for (uint8_t slot = 1; slot <= kMaxRfProfiles; ++slot) {
    if (records_[slot - 1].slot == 0) {
      return slot;
    }
  }
  return 0;
}

const RfProfileRecord *RfProfileRepository::Records() const { return records_; }

const RfProfileRecord *RfProfileRepository::FindByEvent(
    const ReceiverEvent &event) const {
  for (const auto &record : records_) {
    if (record.slot == 0 || !record.enabled) {
      continue;
    }

    if (MatchesEvent(record, event)) {
      return &record;
    }
  }
  return nullptr;
}

RfProfileSaveResult RfProfileRepository::SaveCapture(
    const ReceiverEvent &event, const RfProfileMetadata &metadata,
    uint32_t nowMs) {
  RfProfileSaveResult result{};
  if (event.capture.pulseCount == 0) {
    return result;
  }

  for (auto &record : records_) {
    if (record.slot == 0 || !MatchesEvent(record, event)) {
      continue;
    }

    record.lastSeenAtMs = nowMs;
    if (metadata.name[0] != '\0') {
      std::snprintf(record.name, sizeof(record.name), "%s", metadata.name);
    }
    std::snprintf(record.notes, sizeof(record.notes), "%s", metadata.notes);
    std::snprintf(record.siteId, sizeof(record.siteId), "%s", metadata.siteId);
    std::snprintf(record.wardId, sizeof(record.wardId), "%s", metadata.wardId);
    std::snprintf(record.roomId, sizeof(record.roomId), "%s", metadata.roomId);
    std::snprintf(record.bedId, sizeof(record.bedId), "%s", metadata.bedId);
    record.remoteButtonType = metadata.remoteButtonType;
    record.enabled = metadata.enabled;
    Save();
    result.status = RfProfileSaveStatus::kDuplicate;
    result.record = record;
    return result;
  }

  const uint8_t slot = FindFreeSlot();
  if (slot == 0) {
    result.status = RfProfileSaveStatus::kCapacityFull;
    return result;
  }

  RfProfileRecord record{};
  record.slot = slot;
  record.kind = DetermineKind(event);
  record.protocol = event.frame.protocol;
  record.decodeStatus = event.decodeStatus;
  record.rawCode = event.frame.rawCode;
  record.remoteId = event.frame.remoteId;
  record.buttonCode = event.frame.buttonCode;
  record.bitLength = event.frame.bitLength;
  record.pulseLengthUs = event.frame.pulseLengthUs;
  record.shortestPulseUs = event.shortestPulseUs;
  record.pulseCount = static_cast<uint16_t>(event.capture.pulseCount);
  record.startedHigh = event.capture.startedHigh;
  std::snprintf(record.name, sizeof(record.name), "%s", metadata.name);
  std::snprintf(record.notes, sizeof(record.notes), "%s", metadata.notes);
  std::snprintf(record.siteId, sizeof(record.siteId), "%s", metadata.siteId);
  std::snprintf(record.wardId, sizeof(record.wardId), "%s", metadata.wardId);
  std::snprintf(record.roomId, sizeof(record.roomId), "%s", metadata.roomId);
  std::snprintf(record.bedId, sizeof(record.bedId), "%s", metadata.bedId);
  record.remoteButtonType = metadata.remoteButtonType;
  record.enabled = metadata.enabled;
  BuildSignature(event, record.signature, sizeof(record.signature));
  record.createdAtMs = nowMs;
  record.lastSeenAtMs = nowMs;
  CopyCapturePulses(event, record);

  records_[slot - 1] = record;
  if (!Save()) {
    records_[slot - 1] = {};
    return result;
  }

  result.status = RfProfileSaveStatus::kSaved;
  result.record = record;
  return result;
}

void RfProfileRepository::BuildSignature(const ReceiverEvent &event,
                                         char *buffer, size_t bufferSize) {
  if (buffer == nullptr || bufferSize < 4) {
    return;
  }

  const uint16_t unit = event.frame.pulseLengthUs != 0
                            ? event.frame.pulseLengthUs
                            : (event.shortestPulseUs != 0 ? event.shortestPulseUs
                                                          : 1U);
  size_t offset = 0;
  buffer[offset++] = event.capture.startedHigh ? 'H' : 'L';
  buffer[offset++] = ':';

  for (size_t index = 0;
       index < event.capture.pulseCount && offset + 1 < bufferSize; ++index) {
    const uint16_t pulse = event.capture.pulses[index];
    uint16_t units = static_cast<uint16_t>((pulse + (unit / 2U)) / unit);
    if (units == 0) {
      units = 1;
    }
    if (units > 15U) {
      units = 15U;
    }
    buffer[offset++] = kSignatureDigits[units];
  }

  buffer[offset] = '\0';
}

bool RfProfileRepository::Save() {
  char tempPath[64]{};
  std::snprintf(tempPath, sizeof(tempPath), "%s.tmp", kRfProfileStorePath);

  File file = LittleFS.open(tempPath, FILE_WRITE);
  if (!file) {
    return false;
  }

  const RfProfileStoreHeader header{kRfProfileStoreVersion};
  const size_t headerWritten =
      file.write(reinterpret_cast<const uint8_t *>(&header), sizeof(header));
  const size_t recordsWritten =
      file.write(reinterpret_cast<const uint8_t *>(records_), sizeof(records_));
  file.close();
  if (headerWritten != sizeof(header) || recordsWritten != sizeof(records_)) {
    LittleFS.remove(tempPath);
    return false;
  }

  LittleFS.remove(kRfProfileStorePath);
  return LittleFS.rename(tempPath, kRfProfileStorePath);
}

RfProfileKind RfProfileRepository::DetermineKind(const ReceiverEvent &event) {
  if (event.decodeStatus != RfDecodeStatus::kOk) {
    return RfProfileKind::kRawPulseProfile;
  }

  if (event.frame.protocol == RfProtocol::kEv1527) {
    return RfProfileKind::kEv1527Decoded;
  }

  return RfProfileKind::kDecodedOther;
}

bool RfProfileRepository::MatchesEvent(const RfProfileRecord &record,
                                       const ReceiverEvent &event) {
  if (record.slot == 0) {
    return false;
  }

  if (record.decodeStatus == RfDecodeStatus::kOk &&
      event.decodeStatus == RfDecodeStatus::kOk) {
    return record.protocol == event.frame.protocol &&
           record.rawCode == event.frame.rawCode &&
           record.buttonCode == event.frame.buttonCode &&
           record.bitLength == event.frame.bitLength;
  }

  char signature[kRfProfileSignatureLength]{};
  BuildSignature(event, signature, sizeof(signature));
  return record.decodeStatus == event.decodeStatus &&
         record.pulseCount == event.capture.pulseCount &&
         std::strncmp(record.signature, signature, sizeof(record.signature)) == 0;
}

void RfProfileRepository::CopyCapturePulses(const ReceiverEvent &event,
                                            RfProfileRecord &record) {
  const size_t limit =
      event.capture.pulseCount < kMaxCapturedPulses ? event.capture.pulseCount
                                                    : kMaxCapturedPulses;
  for (size_t index = 0; index < limit; ++index) {
    record.pulses[index] = event.capture.pulses[index];
  }
}

}  // namespace rf
