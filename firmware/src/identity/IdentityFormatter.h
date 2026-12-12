#pragma once

#include <cctype>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace identity {

inline void SafeWrite(char *out, size_t outSize, const char *value) {
  if (out == nullptr || outSize == 0) {
    return;
  }
  std::snprintf(out, outSize, "%s", value == nullptr ? "" : value);
}

inline void FormatMacAddress(const uint8_t mac[6], char *out, size_t outSize) {
  if (mac == nullptr) {
    SafeWrite(out, outSize, "");
    return;
  }

  std::snprintf(out, outSize, "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1],
                mac[2], mac[3], mac[4], mac[5]);
}

inline void FormatDeviceId(const char *prefix, const uint8_t mac[6], char *out,
                           size_t outSize) {
  if (mac == nullptr) {
    SafeWrite(out, outSize, "");
    return;
  }

  std::snprintf(out, outSize, "%s-%02X%02X", prefix == nullptr ? "" : prefix,
                mac[4], mac[5]);
}

inline void FormatLowerHostname(const char *prefix, const uint8_t mac[6],
                                char *out, size_t outSize) {
  char lowerPrefix[24] = {};
  const char *source = prefix == nullptr ? "" : prefix;
  const size_t sourceLen = std::strlen(source);
  const size_t copyLen = sourceLen < sizeof(lowerPrefix) - 1
                             ? sourceLen
                             : sizeof(lowerPrefix) - 1;

  for (size_t index = 0; index < copyLen; ++index) {
    lowerPrefix[index] =
        static_cast<char>(std::tolower(static_cast<unsigned char>(source[index])));
  }

  if (mac == nullptr) {
    SafeWrite(out, outSize, lowerPrefix);
    return;
  }

  std::snprintf(out, outSize, "%s-%02x%02x", lowerPrefix, mac[4], mac[5]);
}

}  // namespace identity

