#pragma once

#include "rf/RfTypes.h"

namespace rf {

class Ev1527Decoder {
 public:
  explicit Ev1527Decoder(const Ev1527DecodeSettings &settings);
  DecodeResult Decode(const RfCaptureFrame &frame) const;

 private:
  DecodeResult DecodeWindow(const RfCaptureFrame &frame, size_t startIndex,
                            size_t endIndex, uint8_t longPulseFactor) const;
  uint16_t FindShortestPulse(const RfCaptureFrame &frame, size_t startIndex,
                             size_t endIndex) const;
  bool IsWithinTolerance(uint16_t value, uint16_t target) const;
  bool IsSyncPair(uint16_t first, uint16_t second, uint16_t shortPulse) const;

  Ev1527DecodeSettings settings_{};
};

}  // namespace rf
