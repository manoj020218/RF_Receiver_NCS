#pragma once

#include <cstdint>

#include "driver/gpio.h"
#include "nurse/NurseSettings.h"

namespace nurse {

/* Relay (NO / COM / NC) for a strobe or siren. Drive level per board
 * (board::kRelayActiveLow); the off level is written before the pin becomes an output. */
class RelayService {
 public:
  void Begin(gpio_num_t pin, bool activeLow);
  /* A call event that should alert (new call, repeat, overdue). */
  void Trigger(const NurseSettings &settings, uint32_t nowMs);
  /* Called every loop with the number of open calls. */
  void Tick(const NurseSettings &settings, size_t openCalls, uint32_t nowMs);
  /* Stop now (all calls attended, or a test is over). */
  void Stop();
  /* On for ms, whatever the mode (test button). */
  void Test(uint32_t ms, uint32_t nowMs);
  bool IsOn() const { return on_; }
  bool Available() const { return pin_ != GPIO_NUM_NC; }

 private:
  void Drive(bool on);

  gpio_num_t pin_ = GPIO_NUM_NC;
  bool activeLow_ = false;
  bool on_ = false;
  uint8_t edgesLeft_ = 0;      // pulse mode: remaining on/off edges
  uint32_t nextEdgeMs_ = 0;
  uint32_t offAtMs_ = 0;       // timed / until-attended limit (0 = none)
  bool latched_ = false;       // until-attended
};

}  // namespace nurse
