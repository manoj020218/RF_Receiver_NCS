#include <unity.h>

#include "rf/RfFrameValidator.h"
#include "../../../src/rf/RfFrameValidator.cpp"

namespace {

rf::DecodedRfFrame MakeFrame(uint32_t rawCode) {
  rf::DecodedRfFrame frame{};
  frame.rawCode = rawCode;
  frame.bitLength = 24;
  frame.protocol = rf::RfProtocol::kEv1527;
  return frame;
}

void TestAcceptsAfterThreeMatches() {
  rf::RfFrameValidator validator({3, 800, 1200});

  auto result = validator.PushFrame(MakeFrame(0xABCDE1), 0);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(rf::ValidationStatus::kCandidateStarted),
                        static_cast<int>(result.status));

  result = validator.PushFrame(MakeFrame(0xABCDE1), 100);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(rf::ValidationStatus::kCandidateUpdated),
                        static_cast<int>(result.status));

  result = validator.PushFrame(MakeFrame(0xABCDE1), 200);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(rf::ValidationStatus::kAccepted),
                        static_cast<int>(result.status));
  TEST_ASSERT_EQUAL_UINT8(3, result.frame.repeatCount);
}

void TestRejectsRepeatedAcceptedPressDuringDebounce() {
  rf::RfFrameValidator validator({3, 800, 1200});

  validator.PushFrame(MakeFrame(0xABCDE1), 0);
  validator.PushFrame(MakeFrame(0xABCDE1), 100);
  validator.PushFrame(MakeFrame(0xABCDE1), 200);

  const auto result = validator.PushFrame(MakeFrame(0xABCDE1), 500);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(rf::ValidationStatus::kRepeatedPress),
                        static_cast<int>(result.status));
}

}  // namespace

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(TestAcceptsAfterThreeMatches);
  RUN_TEST(TestRejectsRepeatedAcceptedPressDuringDebounce);
  return UNITY_END();
}

