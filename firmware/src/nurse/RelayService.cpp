#include "nurse/RelayService.h"

#include <Arduino.h>

namespace nurse {

void RelayService::Begin(gpio_num_t pin, bool activeLow) {
  pin_ = pin;
  activeLow_ = activeLow;
  if (pin_ == GPIO_NUM_NC) return;
  digitalWrite(static_cast<int>(pin_), activeLow_ ? HIGH : LOW);  // off, before OUTPUT
  // Low-trigger 5 V relay modules pull IN up to 5 V: a 3.3 V "HIGH" still lights their opto
  // and the relay stays on. Open drain: on = pulled to GND, off = released (the module's own
  // pull-up turns it off). Active-high relay drivers keep a normal push-pull output.
  pinMode(static_cast<int>(pin_), activeLow_ ? OUTPUT_OPEN_DRAIN : OUTPUT);
  Drive(false);
}

void RelayService::Drive(bool on) {
  on_ = on;
  if (pin_ != GPIO_NUM_NC) digitalWrite(static_cast<int>(pin_), (on != activeLow_) ? HIGH : LOW);
}

void RelayService::Trigger(const NurseSettings &settings, uint32_t nowMs) {
  switch (settings.relayMode) {
    case RelayMode::kPulse:
      // Restart the pattern: on now, then (2 * count - 1) more edges.
      latched_ = false;
      offAtMs_ = 0;
      Drive(true);
      edgesLeft_ = static_cast<uint8_t>(settings.pulseCount * 2 - 1);
      nextEdgeMs_ = nowMs + settings.pulseMs;
      break;
    case RelayMode::kTimed:
      edgesLeft_ = 0;
      latched_ = false;
      Drive(true);
      offAtMs_ = nowMs + static_cast<uint32_t>(settings.onSeconds) * 1000UL;
      if (offAtMs_ == 0) offAtMs_ = 1;
      break;
    case RelayMode::kUntilAttended:
      // Every alert turns it (back) on and restarts the optional time limit.
      edgesLeft_ = 0;
      latched_ = true;
      Drive(true);
      offAtMs_ = settings.onSeconds == 0
                     ? 0
                     : nowMs + static_cast<uint32_t>(settings.onSeconds) * 1000UL;
      if (settings.onSeconds != 0 && offAtMs_ == 0) offAtMs_ = 1;
      break;
    default:
      break;
  }
}

void RelayService::Tick(const NurseSettings &settings, size_t openCalls,
                        uint32_t nowMs) {
  if (settings.relayMode == RelayMode::kOff) {
    if (on_ || latched_ || edgesLeft_) Stop();
    return;
  }
  if (edgesLeft_ > 0 && static_cast<int32_t>(nowMs - nextEdgeMs_) >= 0) {
    Drive(!on_);
    --edgesLeft_;
    nextEdgeMs_ = nowMs + (on_ ? settings.pulseMs : settings.pulseGapMs);
  }
  if (latched_ && openCalls == 0) {
    Stop();
    return;
  }
  if (offAtMs_ != 0 && static_cast<int32_t>(nowMs - offAtMs_) >= 0) {
    offAtMs_ = 0;
    Drive(false);   // time limit reached (timed, or until-attended with a limit)
  }
}

void RelayService::Test(uint32_t ms, uint32_t nowMs) {
  edgesLeft_ = 0;
  latched_ = false;
  Drive(true);
  offAtMs_ = nowMs + ms;
  if (offAtMs_ == 0) offAtMs_ = 1;
}

void RelayService::Stop() {
  edgesLeft_ = 0;
  offAtMs_ = 0;
  latched_ = false;
  Drive(false);
}

}  // namespace nurse
