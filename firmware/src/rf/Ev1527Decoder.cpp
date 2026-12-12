#include "rf/Ev1527Decoder.h"

namespace rf {

Ev1527Decoder::Ev1527Decoder(const Ev1527DecodeSettings &settings)
    : settings_(settings) {
}

DecodeResult Ev1527Decoder::Decode(const RfCaptureFrame &frame) const {
  if (frame.pulseCount < 4) {
    return {};
  }

  DecodeResult lastFailure{};
  lastFailure.status = RfDecodeStatus::kInvalidBitCount;
  const size_t maxTrim =
      static_cast<size_t>(settings_.maxTrimPulses < frame.pulseCount
                              ? settings_.maxTrimPulses
                              : frame.pulseCount - 1);

  for (size_t trimStart = 0; trimStart <= maxTrim; ++trimStart) {
    for (size_t trimEnd = 0; trimEnd <= maxTrim; ++trimEnd) {
      if (trimStart + trimEnd >= frame.pulseCount) {
        continue;
      }

      const size_t endIndex = frame.pulseCount - trimEnd;
      DecodeResult result =
          DecodeWindow(frame, trimStart, endIndex, settings_.longPulseFactor);
      if (result.status == RfDecodeStatus::kOk) {
        return result;
      }
      if (result.status == RfDecodeStatus::kInvalidTiming) {
        lastFailure.status = RfDecodeStatus::kInvalidTiming;
      }

      if (settings_.secondaryLongPulseFactor != 0 &&
          settings_.secondaryLongPulseFactor != settings_.longPulseFactor) {
        result = DecodeWindow(frame, trimStart, endIndex,
                              settings_.secondaryLongPulseFactor);
        if (result.status == RfDecodeStatus::kOk) {
          return result;
        }
        if (result.status == RfDecodeStatus::kInvalidTiming) {
          lastFailure.status = RfDecodeStatus::kInvalidTiming;
        }
      }
    }
  }

  return lastFailure;
}

DecodeResult Ev1527Decoder::DecodeWindow(const RfCaptureFrame &frame,
                                         size_t startIndex, size_t endIndex,
                                         uint8_t longPulseFactor) const {
  DecodeResult result{};
  if (endIndex <= startIndex || endIndex - startIndex < 4) {
    return result;
  }

  const uint16_t shortPulse = FindShortestPulse(frame, startIndex, endIndex);
  if (shortPulse == 0) {
    return result;
  }

  const size_t dataStartIndex =
      endIndex - startIndex >= 2 &&
              IsSyncPair(frame.pulses[startIndex], frame.pulses[startIndex + 1],
                         shortPulse)
          ? startIndex + 2
          : startIndex;

  const size_t bitPulseCount = endIndex - dataStartIndex;
  const size_t bitCount = bitPulseCount / 2;
  if (bitPulseCount % 2 != 0 || bitCount < settings_.minBits ||
      bitCount > settings_.maxBits) {
    result.status = RfDecodeStatus::kInvalidBitCount;
    return result;
  }

  const uint16_t longPulse = shortPulse * longPulseFactor;
  uint32_t rawCode = 0;
  for (size_t index = dataStartIndex; index < endIndex; index += 2) {
    rawCode <<= 1;
    const uint16_t first = frame.pulses[index];
    const uint16_t second = frame.pulses[index + 1];
    const bool zeroBit = IsWithinTolerance(first, shortPulse) &&
                         IsWithinTolerance(second, longPulse);
    const bool oneBit = IsWithinTolerance(first, longPulse) &&
                        IsWithinTolerance(second, shortPulse);
    if (!zeroBit && !oneBit) {
      result.status = RfDecodeStatus::kInvalidTiming;
      return result;
    }

    rawCode |= oneBit ? 1U : 0U;
  }

  result.status = RfDecodeStatus::kOk;
  result.frame.rawCode = rawCode;
  result.frame.bitLength = static_cast<uint8_t>(bitCount);
  result.frame.pulseLengthUs = shortPulse;
  result.frame.protocol = RfProtocol::kEv1527;
  result.frame.remoteId = rawCode >> 4;
  result.frame.buttonCode = static_cast<uint8_t>(rawCode & 0x0F);
  return result;
}

uint16_t Ev1527Decoder::FindShortestPulse(const RfCaptureFrame &frame,
                                          size_t startIndex,
                                          size_t endIndex) const {
  uint16_t shortest = 0;
  for (size_t index = startIndex; index < endIndex; ++index) {
    const uint16_t pulse = frame.pulses[index];
    if (pulse == 0) {
      continue;
    }

    shortest = shortest == 0 || pulse < shortest ? pulse : shortest;
  }
  return shortest;
}

bool Ev1527Decoder::IsWithinTolerance(uint16_t value, uint16_t target) const {
  const uint32_t lower = target * (100U - settings_.tolerancePercent);
  const uint32_t upper = target * (100U + settings_.tolerancePercent);
  const uint32_t scaled = static_cast<uint32_t>(value) * 100U;
  return scaled >= lower && scaled <= upper;
}

bool Ev1527Decoder::IsSyncPair(uint16_t first, uint16_t second,
                               uint16_t shortPulse) const {
  const uint16_t syncThreshold = shortPulse * 8U;
  return (IsWithinTolerance(first, shortPulse) && second >= syncThreshold) ||
         (IsWithinTolerance(second, shortPulse) && first >= syncThreshold);
}

}  // namespace rf
