#pragma once

#include <cstddef>
#include <cstdint>

#include "rf/RfTypes.h"

namespace rf {

inline constexpr size_t kMaxRfProfiles = 20;
inline constexpr size_t kRfProfileSignatureLength = 128;
inline constexpr uint8_t kRfProfileSyntheticSlotBase = 100;

enum class RfProfileKind : uint8_t {
  kUnknownRaw = 0,
  kEv1527Decoded,
  kDecodedOther,
  kRawPulseProfile,
};

enum class RfProfileSaveStatus : uint8_t {
  kSaved = 0,
  kDuplicate,
  kCapacityFull,
  kInvalidObservation,
};

struct RfProfileMetadata {
  char name[32]{};
  char notes[64]{};
  char siteId[16]{};
  char wardId[16]{};
  char roomId[16]{};
  char bedId[16]{};
  uint8_t remoteButtonType = 0;
  bool enabled = true;
};

struct RfProfileRecord {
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
  char siteId[16]{};
  char wardId[16]{};
  char roomId[16]{};
  char bedId[16]{};
  uint8_t remoteButtonType = 0;
  bool enabled = true;
  char signature[kRfProfileSignatureLength]{};
  uint32_t createdAtMs = 0;
  uint32_t lastSeenAtMs = 0;
  uint16_t pulses[kMaxCapturedPulses]{};
};

struct RfProfileSaveResult {
  RfProfileSaveStatus status = RfProfileSaveStatus::kInvalidObservation;
  RfProfileRecord record{};
};

inline constexpr uint8_t ProfileSlotToRemoteSlot(uint8_t slot) {
  return slot == 0 ? 0 : static_cast<uint8_t>(kRfProfileSyntheticSlotBase + slot);
}

}  // namespace rf
