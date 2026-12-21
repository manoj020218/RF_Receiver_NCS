#include <Arduino.h>

#include "app/AppController.h"
#include "board/BoardConfig.h"
#include "config/FactoryReset.h"

namespace app {

namespace {

constexpr uint32_t kResetHoldMs = 10000;   // hold this long to erase everything
constexpr uint32_t kResetFeedbackMs = 3000; // from here the LEDs blink slowly: keep holding
constexpr uint32_t kResetForceMs = 5000;    // accepted but still held this long: erase anyway
constexpr uint32_t kDebounceMs = 50;

void EraseAndRestart() {
  config::EraseEverything();
  delay(300);
  ESP.restart();
}

}  // namespace

/* External factory-reset button: GPIO to GND, internal pull-up.
 *   hold 3 s  -> both LEDs blink slowly ("keep holding"); let go to cancel
 *   hold 10 s -> both LEDs blink very fast ("done, let go"); erase + restart when released
 *               (or 5 s later if still held). */
void AppController::TickResetButton(uint32_t nowMs) {
  const gpio_num_t pin = board::kBoardProfile.pins.factoryResetGpio;
  if (pin == board::kUnusedGpio) return;
  static bool configured = false;
  if (!configured) {
    pinMode(static_cast<int>(pin), INPUT_PULLUP);
    configured = true;
    return;
  }
  const bool pressed = digitalRead(static_cast<int>(pin)) == LOW;

  if (resetAcceptedMs_ != 0) {   // reset accepted: wait for the finger to come off
    DriveResetLeds(nowMs);
    if (!pressed || nowMs - resetAcceptedMs_ >= kResetForceMs) {
      relay_.Stop();
      EraseAndRestart();
    }
    return;
  }
  if (!pressed) {
    resetArmed_ = true;
    resetPressedMs_ = 0;
    resetLedMode_ = 0;
    return;
  }
  if (!resetArmed_) return;
  if (resetPressedMs_ == 0) {
    resetPressedMs_ = nowMs;
    return;
  }
  const uint32_t held = nowMs - resetPressedMs_;
  if (held < kDebounceMs || held < kResetFeedbackMs) return;
  if (held >= kResetHoldMs) {
    resetLedMode_ = 2;
    resetAcceptedMs_ = nowMs;
  } else {
    resetLedMode_ = 1;
  }
  DriveResetLeds(nowMs);
}

void AppController::DriveResetLeds(uint32_t nowMs) {
  const uint32_t half = resetLedMode_ == 2 ? 60 : 400;
  const bool on = ((nowMs / half) % 2) == 0;
  digitalWrite(static_cast<int>(board::kBoardProfile.pins.statusLedGpio), on ? LOW : HIGH);  // onboard, active low
  if (board::kBoardProfile.pins.externalSignalLedGpio != board::kUnusedGpio) {
    digitalWrite(static_cast<int>(board::kBoardProfile.pins.externalSignalLedGpio), on ? HIGH : LOW);
  }
}

}  // namespace app
