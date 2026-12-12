#pragma once

#include <cstddef>
#include <cstdint>

#include "ota/OtaTypes.h"

namespace ota {

class OtaManager {
 public:
  bool Begin(const char *currentVersion);
  void MarkAppValid();
  bool BeginLocal(size_t sizeBytes, char *error, size_t errorSize);
  bool WriteLocal(const uint8_t *data, size_t dataLen, char *error, size_t errorSize);
  bool FinalizeLocal(char *error, size_t errorSize);
  void AbortLocal(const char *reason);
  bool RequestCloudUpdate(const OtaRequest &request, char *error, size_t errorSize);
  void Tick(uint32_t nowMs);
  bool IsBusy() const;
  bool ShouldReboot() const;
  void ClearRebootFlag();
  const char *Phase() const;
  const char *Message() const;

 private:
  bool RunCloudUpdate();
};

}  // namespace ota

