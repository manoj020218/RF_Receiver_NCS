#pragma once

#include <ArduinoJson.h>

#include <cstddef>
#include <cstdint>

namespace nurse {

inline constexpr size_t kMaxWards = 8;
inline constexpr size_t kWardNameLen = 16;   // matches RemoteRecord::wardId

enum class RelayMode : uint8_t {
  kOff = 0,            // relay never used
  kPulse = 1,          // pulseCount pulses of pulseMs, pulseGapMs apart, per trigger
  kTimed = 2,          // on for onSeconds per trigger
  kUntilAttended = 3,  // on while any call is open (onSeconds > 0 = at most that long)
};

const char *RelayModeName(RelayMode mode);

/* What the system is used for (0.3.0). Only wording changes; behaviour is the same. */
enum class ServiceMode : uint8_t { kHospital = 0, kHotel = 1, kRestaurant = 2, kOffice = 3, kHome = 4 };
const char *ServiceModeName(ServiceMode mode);

/* Nurse-call behaviour, set from the app or the web page. Stored in NVS
 * ("nurse"), apart from the network settings so a change here never touches Wi-Fi. */
struct NurseSettings {
  // Relay (NO / COM / NC) for a strobe or siren. Default: one 0.2 s pulse per new call.
  RelayMode relayMode = RelayMode::kPulse;
  uint16_t pulseMs = 200;
  uint8_t pulseCount = 1;
  uint16_t pulseGapMs = 300;
  uint16_t onSeconds = 60;
  bool relayOnRepeat = true;     // patient pressed again
  bool relayOnOverdue = true;    // nobody attended in overdueMinutes

  uint8_t holdAttendSeconds = 2;    // hold the bed button this long to attend; 0 = off (0.2.2: was 10; bench 2026-12-20)
  uint8_t overdueMinutes = 3;       // 0 = no overdue reminder

  int16_t tzOffsetMinutes = 330;    // India (UTC+5:30) until the app sets it

  char wards[kMaxWards][kWardNameLen]{};   // names offered when a bed is set up
};

class NurseSettingsStore {
 public:
  void Begin();
  const NurseSettings &settings() const { return settings_; }
  /* Applies the fields present in `patch`; returns false with `error` on a bad value. */
  bool Apply(JsonVariantConst patch, char *error, size_t errorSize);
  void Fill(JsonObject out) const;
  void SetTzOffset(int16_t minutes);
  ServiceMode mode() const { return mode_; }

 private:
  void Save() const;
  NurseSettings settings_{};
  ServiceMode mode_ = ServiceMode::kHospital;   // NVS "nurse"/"mode"
};

}  // namespace nurse
