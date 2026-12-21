#include <Arduino.h>

#include "app/AppController.h"
#include "board/BoardConfig.h"
#include "config/FactoryReset.h"

namespace app {

namespace {

constexpr uint32_t kResetHoldMs = 10000;   // hold this long to erase everything
constexpr uint32_t kResetWarnMs = 5000;    // from here the LEDs blink fast
constexpr uint32_t kDebounceMs = 50;

}  // namespace

/* External factory-reset button: GPIO to GND, internal pull-up. Hold 10 s → erase
 * everything and restart. From 5 s both LEDs blink fast; let go to cancel. */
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
  if (!pressed) {
    resetArmed_ = true;
    resetPressedMs_ = 0;
    return;
  }
  if (!resetArmed_) return;
  if (resetPressedMs_ == 0) {
    resetPressedMs_ = nowMs;
    return;
  }
  const uint32_t held = nowMs - resetPressedMs_;
  if (held < kDebounceMs || held < kResetWarnMs) return;

  const bool blink = ((nowMs / 100) % 2) == 0;
  digitalWrite(static_cast<int>(board::kBoardProfile.pins.statusLedGpio), blink ? LOW : HIGH);  // onboard, active low
  if (board::kBoardProfile.pins.externalSignalLedGpio != board::kUnusedGpio) {
    digitalWrite(static_cast<int>(board::kBoardProfile.pins.externalSignalLedGpio), blink ? HIGH : LOW);
  }
  if (held >= kResetHoldMs) {
    relay_.Stop();
    config::EraseEverything();
    delay(300);
    ESP.restart();
  }
}

}  // namespace app
