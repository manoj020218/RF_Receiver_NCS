#pragma once

#include <cstdint>

namespace config {

inline constexpr uint32_t kStorageSchemaVersion = 1;
inline constexpr bool kLittleFsFormatOnFail = true;
inline constexpr uint16_t kRfFrameGapUs = 5000;
inline constexpr uint8_t kRfMinimumCapturePulses = 8;
#if defined(JNX_RF_DEV_BUILD)
inline constexpr uint8_t kRfMinimumMatches = 2;
inline constexpr uint16_t kRfValidationWindowMs = 1000;
inline constexpr uint16_t kRfPressDebounceMs = 1200;
inline constexpr uint8_t kRfDecodeTolerancePercent = 40;
inline constexpr uint8_t kRfLongPulseFactor = 3;
inline constexpr uint8_t kRfAlternateLongPulseFactor = 2;
inline constexpr uint8_t kRfMaxTrimPulses = 2;
#else
inline constexpr uint8_t kRfMinimumMatches = 3;
inline constexpr uint16_t kRfValidationWindowMs = 800;
inline constexpr uint16_t kRfPressDebounceMs = 1200;
inline constexpr uint8_t kRfDecodeTolerancePercent = 35;
inline constexpr uint8_t kRfLongPulseFactor = 3;
inline constexpr uint8_t kRfAlternateLongPulseFactor = 0;
inline constexpr uint8_t kRfMaxTrimPulses = 1;
#endif
inline constexpr uint8_t kRfMinimumBits = 20;
inline constexpr uint8_t kRfMaximumBits = 28;

}  // namespace config
