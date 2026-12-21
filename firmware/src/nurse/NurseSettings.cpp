#include "nurse/NurseSettings.h"

#include <Preferences.h>

#include <cstdio>
#include <cstring>

namespace nurse {

namespace {

constexpr char kNamespace[] = "nurse";
constexpr char kKey[] = "settings";
constexpr uint16_t kVersion = 1;

struct Stored {
  uint16_t version;
  uint16_t size;
  NurseSettings settings;
};

bool InRange(JsonVariantConst v, long lo, long hi) {
  if (!v.is<long>()) return false;
  const long n = v.as<long>();
  return n >= lo && n <= hi;
}

}  // namespace

const char *RelayModeName(RelayMode mode) {
  switch (mode) {
    case RelayMode::kOff:
      return "off";
    case RelayMode::kPulse:
      return "pulse";
    case RelayMode::kTimed:
      return "timed";
    case RelayMode::kUntilAttended:
      return "until_attended";
    default:
      return "off";
  }
}

const char *ServiceModeName(ServiceMode mode) {
  switch (mode) {
    case ServiceMode::kHotel: return "hotel";
    case ServiceMode::kRestaurant: return "restaurant";
    case ServiceMode::kOffice: return "office";
    case ServiceMode::kHome: return "home";
    default: return "hospital";
  }
}

void NurseSettingsStore::Begin() {
  Preferences p;
  if (!p.begin(kNamespace, true)) return;
  Stored stored{};
  if (p.getBytesLength(kKey) == sizeof(stored) &&
      p.getBytes(kKey, &stored, sizeof(stored)) == sizeof(stored) &&
      stored.version == kVersion && stored.size == sizeof(NurseSettings)) {
    settings_ = stored.settings;
  }
  const uint8_t mode = p.getUChar("mode", 0);
  if (mode <= static_cast<uint8_t>(ServiceMode::kHome)) mode_ = static_cast<ServiceMode>(mode);
  p.end();
}

void NurseSettingsStore::Save() const {
  Preferences p;
  if (!p.begin(kNamespace, false)) return;
  Stored stored{kVersion, sizeof(NurseSettings), settings_};
  p.putBytes(kKey, &stored, sizeof(stored));
  p.putUChar("mode", static_cast<uint8_t>(mode_));
  p.end();
}

void NurseSettingsStore::SetTzOffset(int16_t minutes) {
  if (minutes == settings_.tzOffsetMinutes) return;
  settings_.tzOffsetMinutes = minutes;
  Save();
}

bool NurseSettingsStore::Apply(JsonVariantConst patch, char *error,
                               size_t errorSize) {
  NurseSettings next = settings_;
  auto fail = [&](const char *msg) {
    std::snprintf(error, errorSize, "%s", msg);
    return false;
  };

  JsonVariantConst relay = patch["relay"];
  if (!relay.isNull()) {
    if (!relay["mode"].isNull()) {
      const char *mode = relay["mode"] | "";
      if (!std::strcmp(mode, "off")) next.relayMode = RelayMode::kOff;
      else if (!std::strcmp(mode, "pulse")) next.relayMode = RelayMode::kPulse;
      else if (!std::strcmp(mode, "timed")) next.relayMode = RelayMode::kTimed;
      else if (!std::strcmp(mode, "until_attended")) next.relayMode = RelayMode::kUntilAttended;
      else return fail("relay.mode must be off, pulse, timed or until_attended");
    }
    if (!relay["pulseMs"].isNull()) {
      if (!InRange(relay["pulseMs"], 50, 10000)) return fail("relay.pulseMs must be 50 to 10000");
      next.pulseMs = relay["pulseMs"].as<uint16_t>();
    }
    if (!relay["pulseCount"].isNull()) {
      if (!InRange(relay["pulseCount"], 1, 20)) return fail("relay.pulseCount must be 1 to 20");
      next.pulseCount = relay["pulseCount"].as<uint8_t>();
    }
    if (!relay["pulseGapMs"].isNull()) {
      if (!InRange(relay["pulseGapMs"], 50, 10000)) return fail("relay.pulseGapMs must be 50 to 10000");
      next.pulseGapMs = relay["pulseGapMs"].as<uint16_t>();
    }
    if (!relay["onSeconds"].isNull()) {
      if (!InRange(relay["onSeconds"], 0, 3600)) return fail("relay.onSeconds must be 0 to 3600");
      next.onSeconds = relay["onSeconds"].as<uint16_t>();
    }
    if (relay["onRepeat"].is<bool>()) next.relayOnRepeat = relay["onRepeat"].as<bool>();
    if (relay["onOverdue"].is<bool>()) next.relayOnOverdue = relay["onOverdue"].as<bool>();
  }

  if (!patch["holdAttendSeconds"].isNull()) {
    if (!InRange(patch["holdAttendSeconds"], 0, 30)) return fail("holdAttendSeconds must be 0 to 30");
    next.holdAttendSeconds = patch["holdAttendSeconds"].as<uint8_t>();
  }
  if (!patch["overdueMinutes"].isNull()) {
    if (!InRange(patch["overdueMinutes"], 0, 60)) return fail("overdueMinutes must be 0 to 60");
    next.overdueMinutes = patch["overdueMinutes"].as<uint8_t>();
  }
  if (!patch["tzOffsetMinutes"].isNull()) {
    if (!InRange(patch["tzOffsetMinutes"], -720, 840)) return fail("tzOffsetMinutes must be -720 to 840");
    next.tzOffsetMinutes = patch["tzOffsetMinutes"].as<int16_t>();
  }

  ServiceMode nextMode = mode_;
  if (!patch["mode"].isNull()) {
    const char *m = patch["mode"] | "";
    if (!std::strcmp(m, "hospital")) nextMode = ServiceMode::kHospital;
    else if (!std::strcmp(m, "hotel")) nextMode = ServiceMode::kHotel;
    else if (!std::strcmp(m, "restaurant")) nextMode = ServiceMode::kRestaurant;
    else if (!std::strcmp(m, "office")) nextMode = ServiceMode::kOffice;
    else if (!std::strcmp(m, "home")) nextMode = ServiceMode::kHome;
    else return fail("mode must be hospital, hotel, restaurant, office or home");
  }

  JsonArrayConst wards = patch["wards"].as<JsonArrayConst>();
  if (!patch["wards"].isNull()) {
    if (wards.isNull() || wards.size() > kMaxWards) return fail("wards must be a list of up to 8 names");
    std::memset(next.wards, 0, sizeof(next.wards));
    size_t i = 0;
    for (JsonVariantConst w : wards) {
      const char *name = w | "";
      const size_t len = std::strlen(name);
      if (len == 0 || len >= kWardNameLen) return fail("each ward name must be 1 to 15 characters");
      for (size_t j = 0; j < i; ++j) {
        if (!std::strcmp(next.wards[j], name)) return fail("ward names must be different");
      }
      std::snprintf(next.wards[i++], kWardNameLen, "%s", name);
    }
  }

  settings_ = next;
  mode_ = nextMode;
  Save();
  return true;
}

void NurseSettingsStore::Fill(JsonObject out) const {
  JsonObject relay = out.createNestedObject("relay");
  relay["mode"] = RelayModeName(settings_.relayMode);
  relay["pulseMs"] = settings_.pulseMs;
  relay["pulseCount"] = settings_.pulseCount;
  relay["pulseGapMs"] = settings_.pulseGapMs;
  relay["onSeconds"] = settings_.onSeconds;
  relay["onRepeat"] = settings_.relayOnRepeat;
  relay["onOverdue"] = settings_.relayOnOverdue;
  out["mode"] = ServiceModeName(mode_);
  out["holdAttendSeconds"] = settings_.holdAttendSeconds;
  out["overdueMinutes"] = settings_.overdueMinutes;
  out["tzOffsetMinutes"] = settings_.tzOffsetMinutes;
  JsonArray wards = out.createNestedArray("wards");
  for (const auto &w : settings_.wards) {
    if (w[0] != '\0') wards.add(w);
  }
}

}  // namespace nurse
