#pragma once

#include "board/PinConfig.h"

namespace board {

struct BoardProfile {
  const char *boardName;
  const char *mcu;
  const char *rfModule;
  PinConfig pins;
};

inline constexpr BoardProfile kBoardProfile{
    "ESP32-C3 Super Mini",
    "ESP32-C3",
    "SRX882 433.92 MHz",
    {
        GPIO_NUM_4,
        GPIO_NUM_3,
        GPIO_NUM_8,
        GPIO_NUM_5,
        kUnusedGpio,  // buzzer
        GPIO_NUM_0,   // factory-reset button to GND (internal pull-up), hold 10 s (0.4.8: was 1)
        GPIO_NUM_7,   // relay module input, ACTIVE LOW (see kRelayActiveLow)
    },
};

// Relay module with a low-level trigger: LOW = relay on, HIGH = off. The pin is driven
// HIGH before it becomes an output; until the firmware runs it floats, and the module's
// own input pull-up (or a 10 k pull-up to 3.3 V on our PCB) keeps the relay off.
inline constexpr bool kRelayActiveLow = true;

}  // namespace board
