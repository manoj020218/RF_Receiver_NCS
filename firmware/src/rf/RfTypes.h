#pragma once

#include <cstddef>
#include <cstdint>

namespace rf {

inline constexpr size_t kMaxCapturedPulses = 96;

enum class RfProtocol : uint8_t { kUnknown = 0, kEv1527 = 1 };
enum class RfDecodeStatus : uint8_t {
  kOk = 0,
  kEmptyFrame,
  kInvalidSync,
  kInvalidBitCount,
  kInvalidTiming,
  kOverflow,
};

enum class ValidationStatus : uint8_t {
  kNone = 0,
  kCandidateStarted,
  kCandidateUpdated,
  kAccepted,
  kRepeatedPress,
  kConflictingFrame,
};

enum class ReceiverEventType : uint8_t {
  kNone = 0,
  kCandidateStarted,
  kCandidateUpdated,
  kAccepted,
  kRepeatedPress,
  kConflict,
  kDecodeFailed,
};

struct RfCaptureFrame {
  uint16_t pulses[kMaxCapturedPulses]{};
  size_t pulseCount = 0;
  bool startedHigh = false;

  void Clear() {
    pulseCount = 0;
    startedHigh = false;
  }
};

struct DecodedRfFrame {
  uint32_t rawCode = 0;
  uint32_t remoteId = 0;
  uint8_t buttonCode = 0;
  uint8_t bitLength = 0;
  uint16_t pulseLengthUs = 0;
  uint8_t repeatCount = 0;
  RfProtocol protocol = RfProtocol::kUnknown;

  bool SameCode(const DecodedRfFrame &other) const {
    return rawCode == other.rawCode && bitLength == other.bitLength &&
           protocol == other.protocol;
  }
};

struct Ev1527DecodeSettings {
  uint8_t minBits = 20;
  uint8_t maxBits = 28;
  uint8_t tolerancePercent = 35;
  uint8_t longPulseFactor = 3;
  uint8_t secondaryLongPulseFactor = 0;
  uint8_t maxTrimPulses = 0;
};

struct ValidationSettings {
  uint8_t minimumMatches = 3;
  uint16_t validationWindowMs = 800;
  uint16_t pressDebounceMs = 1200;
};

struct DecodeResult {
  RfDecodeStatus status = RfDecodeStatus::kEmptyFrame;
  DecodedRfFrame frame{};
};

struct ValidationResult {
  ValidationStatus status = ValidationStatus::kNone;
  DecodedRfFrame frame{};
  uint8_t matches = 0;
};

struct ReceiverEvent {
  ReceiverEventType type = ReceiverEventType::kNone;
  RfDecodeStatus decodeStatus = RfDecodeStatus::kOk;
  DecodedRfFrame frame{};
  uint8_t matchCount = 0;
  RfCaptureFrame capture{};
  uint16_t shortestPulseUs = 0;
};

struct ReceiverDiagnostics {
  uint32_t capturedFrames = 0;
  uint32_t decodeFailures = 0;
  uint32_t acceptedFrames = 0;
  uint32_t repeatedFrames = 0;
  uint32_t conflictingFrames = 0;
  uint32_t overflowFrames = 0;
};

}  // namespace rf
