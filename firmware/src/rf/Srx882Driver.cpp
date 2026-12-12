#include "rf/Srx882Driver.h"

#include <Arduino.h>

namespace rf {

bool Srx882Driver::Begin(const board::PinConfig &pins) {
  pins_ = pins;
  if (pins_.rfDataGpio == board::kUnusedGpio) {
    return false;
  }

  pinMode(static_cast<int>(pins_.rfDataGpio), INPUT);
  if (pins_.rfCsGpio != board::kUnusedGpio) {
    pinMode(static_cast<int>(pins_.rfCsGpio), OUTPUT);
  }

  SetActive(true);
  return true;
}

void Srx882Driver::SetActive(bool active) {
  active_ = active;
  if (pins_.rfCsGpio == board::kUnusedGpio) {
    return;
  }

  digitalWrite(static_cast<int>(pins_.rfCsGpio), active ? HIGH : LOW);
}

bool Srx882Driver::ReadLevel() const {
  return digitalRead(static_cast<int>(pins_.rfDataGpio)) == HIGH;
}

bool Srx882Driver::IsActive() const {
  return active_;
}

}  // namespace rf

