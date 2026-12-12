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
        kUnusedGpio,
        kUnusedGpio,
        GPIO_NUM_7,   // relay: no strapping role, stays low through boot
    },
};

}  // namespace board
