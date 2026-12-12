#pragma once

#include "driver/gpio.h"

namespace board {

struct PinConfig {
  gpio_num_t rfDataGpio;
  gpio_num_t rfCsGpio;
  gpio_num_t statusLedGpio;
  gpio_num_t externalSignalLedGpio;
  gpio_num_t buzzerGpio;
  gpio_num_t factoryResetGpio;
  gpio_num_t relayGpio;   // NO/COM/NC relay driver, active high (needs a pull-down on the board)
};

inline constexpr gpio_num_t kUnusedGpio = static_cast<gpio_num_t>(-1);

}  // namespace board
