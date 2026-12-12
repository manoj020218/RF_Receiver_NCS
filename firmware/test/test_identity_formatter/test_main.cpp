#include <cstdint>

#include <unity.h>

#include "identity/IdentityFormatter.h"

namespace {

void TestFormatMacAddress() {
  const uint8_t mac[6] = {0x24, 0x6F, 0x28, 0xAA, 0xB1, 0xC2};
  char output[18] = {};

  identity::FormatMacAddress(mac, output, sizeof(output));
  TEST_ASSERT_EQUAL_STRING("24:6F:28:AA:B1:C2", output);
}

void TestFormatDeviceIdUsesMacTail() {
  const uint8_t mac[6] = {0x24, 0x6F, 0x28, 0xAA, 0xB1, 0xC2};
  char output[24] = {};

  identity::FormatDeviceId("JNX-RFNC", mac, output, sizeof(output));
  TEST_ASSERT_EQUAL_STRING("JNX-RFNC-B1C2", output);
}

void TestFormatLowerHostnameUsesLowercasePrefix() {
  const uint8_t mac[6] = {0x24, 0x6F, 0x28, 0xAA, 0xB1, 0xC2};
  char output[24] = {};

  identity::FormatLowerHostname("JNX-RFNC", mac, output, sizeof(output));
  TEST_ASSERT_EQUAL_STRING("jnx-rfnc-b1c2", output);
}

}  // namespace

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(TestFormatMacAddress);
  RUN_TEST(TestFormatDeviceIdUsesMacTail);
  RUN_TEST(TestFormatLowerHostnameUsesLowercasePrefix);
  return UNITY_END();
}
