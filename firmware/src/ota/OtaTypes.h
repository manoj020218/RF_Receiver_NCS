#pragma once

namespace ota {

struct OtaRequest {
  char url[192]{};
  char version[32]{};
  char checksum[80]{};
};

}  // namespace ota

