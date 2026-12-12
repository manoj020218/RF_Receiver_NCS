#include <unity.h>

#include "rf/Ev1527Decoder.h"
#include "../../../src/rf/Ev1527Decoder.cpp"

namespace {

rf::RfCaptureFrame MakeFrame(const uint16_t *pulses, size_t count) {
  rf::RfCaptureFrame frame{};
  for (size_t index = 0; index < count; ++index) {
    frame.pulses[index] = pulses[index];
  }
  frame.pulseCount = count;
  return frame;
}

void TestDecodeValidFrame() {
  const uint16_t pulses[] = {320, 960, 960, 320, 320, 960, 960, 320};
  rf::Ev1527Decoder decoder({4, 4, 35, 3});
  const rf::DecodeResult result = decoder.Decode(MakeFrame(pulses, 8));

  TEST_ASSERT_EQUAL_INT(static_cast<int>(rf::RfDecodeStatus::kOk),
                        static_cast<int>(result.status));
  TEST_ASSERT_EQUAL_HEX32(0x5, result.frame.rawCode);
  TEST_ASSERT_EQUAL_UINT8(4, result.frame.bitLength);
}

void TestRejectInvalidTiming() {
  const uint16_t pulses[] = {320, 320, 320, 960, 960, 960, 320, 960};
  rf::Ev1527Decoder decoder({4, 4, 35, 3});
  const rf::DecodeResult result = decoder.Decode(MakeFrame(pulses, 8));

  TEST_ASSERT_EQUAL_INT(static_cast<int>(rf::RfDecodeStatus::kInvalidTiming),
                        static_cast<int>(result.status));
}

}  // namespace

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(TestDecodeValidFrame);
  RUN_TEST(TestRejectInvalidTiming);
  return UNITY_END();
}

