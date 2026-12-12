#include "nurse/TimeService.h"

#include <Arduino.h>
#include <esp_sntp.h>
#include <sys/time.h>
#include <time.h>

namespace nurse {

namespace {

constexpr uint32_t kMinValidEpoch = 1735689600UL;          // 2025-01-01: anything earlier = not set
constexpr uint32_t kInternetFreshMs = 6UL * 3600UL * 1000UL;  // phone time ignored for 6 h after SNTP
volatile bool gSntpSynced = false;

void OnSntpSync(struct timeval *) { gSntpSynced = true; }

}  // namespace

void TimeService::Begin() {
  setenv("TZ", "UTC0", 1);   // records are UTC; the app shows local time
  tzset();
}

void TimeService::Tick(bool stationConnected, uint32_t nowMs) {
  if (stationConnected && !sntpStarted_) {
    sntp_set_time_sync_notification_cb(OnSntpSync);
    configTime(0, 0, "pool.ntp.org", "time.google.com", "time.cloudflare.com");
    sntpStarted_ = true;
    Serial.println("[time] asking internet time servers");
  }
  if (gSntpSynced) {
    gSntpSynced = false;
    if (Epoch() != 0 || time(nullptr) >= static_cast<time_t>(kMinValidEpoch)) {
      if (source_ == TimeSource::kNone) justSet_ = true;
      source_ = TimeSource::kInternet;
      lastSyncMs_ = nowMs;
      Serial.printf("[time] internet time: %lu\n", static_cast<unsigned long>(time(nullptr)));
    }
  }
}

bool TimeService::SetFromClient(uint32_t epochSec, uint32_t nowMs) {
  if (epochSec < kMinValidEpoch) return false;
  if (source_ == TimeSource::kInternet && nowMs - lastSyncMs_ < kInternetFreshMs) {
    return false;   // internet time wins
  }
  const uint32_t current = Epoch();
  const uint32_t diff = current > epochSec ? current - epochSec : epochSec - current;
  if (source_ != TimeSource::kNone && diff < 2) {
    lastSyncMs_ = nowMs;   // already right
    return false;
  }
  timeval tv{static_cast<time_t>(epochSec), 0};
  settimeofday(&tv, nullptr);
  if (source_ == TimeSource::kNone) justSet_ = true;
  if (source_ != TimeSource::kInternet) source_ = TimeSource::kClient;
  lastSyncMs_ = nowMs;
  Serial.printf("[time] set from phone/PC: %lu (was off by %lu s)\n",
                static_cast<unsigned long>(epochSec), static_cast<unsigned long>(diff));
  return true;
}

uint32_t TimeService::Epoch() const {
  if (source_ == TimeSource::kNone) return 0;
  const time_t now = time(nullptr);
  return now >= static_cast<time_t>(kMinValidEpoch) ? static_cast<uint32_t>(now) : 0;
}

const char *TimeService::SourceName() const {
  switch (source_) {
    case TimeSource::kInternet:
      return "internet";
    case TimeSource::kClient:
      return "phone_or_pc";
    default:
      return "not_set";
  }
}

uint32_t TimeService::LastSyncAgeSec(uint32_t nowMs) const {
  return source_ == TimeSource::kNone ? 0 : (nowMs - lastSyncMs_) / 1000UL;
}

bool TimeService::TakeJustSet() {
  const bool was = justSet_;
  justSet_ = false;
  return was;
}

}  // namespace nurse
