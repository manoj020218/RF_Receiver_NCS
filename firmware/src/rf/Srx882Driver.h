#pragma once

#include "board/PinConfig.h"

namespace rf {

class Srx882Driver {
 public:
  bool Begin(const board::PinConfig &pins);
  void SetActive(bool active);
  bool ReadLevel() const;
  bool IsActive() const;

 private:
  board::PinConfig pins_{};
  bool active_ = false;
};

}  // namespace rf

