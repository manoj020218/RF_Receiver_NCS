#pragma once

#include <cstdint>

namespace nurse {

/* Wall-clock time for call records. No RTC chip on the board:
 *  1. internet time (SNTP) whenever the receiver is on Wi-Fi with internet - always wins;
 *  2. otherwise the time of any phone (app) or PC (web page) on the same network,
 *     sent with POST /api/v1/time, e.g. after a power cut.
 * Until one of them arrives, Epoch() is 0 and records keep boot-relative times only. */
enum class TimeSource : uint8_t { kNone = 0, kClient = 1, kInternet = 2 };

class TimeService {
 public:
  void Begin();
  /* Call every loop; starts SNTP once the station is online. */
  void Tick(bool stationConnected, uint32_t nowMs);
  /* From a phone or browser. Ignored while internet time is fresh, unless the clock
   * is not set at all. Returns true when the clock was changed. */
  bool SetFromClient(uint32_t epochSec, uint32_t nowMs);
  uint32_t Epoch() const;          // UTC seconds, 0 = unknown
  bool Valid() const { return source_ != TimeSource::kNone; }
  TimeSource Source() const { return source_; }
  const char *SourceName() const;
  uint32_t LastSyncAgeSec(uint32_t nowMs) const;
  /* True once after the clock is set for the first time on this boot. */
  bool TakeJustSet();

 private:
  TimeSource source_ = TimeSource::kNone;
  uint32_t lastSyncMs_ = 0;
  bool sntpStarted_ = false;
  bool justSet_ = false;
};

}  // namespace nurse
