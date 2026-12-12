#include <unity.h>

#include "remotes/RemoteTypes.h"

namespace {

void TestRemoteRecordMatchesFrame() {
  remotes::RemoteRecord record{};
  record.rawCode = 0xABCDE1;
  record.remoteId = 0xABCDE;
  record.buttonCode = 1;

  rf::DecodedRfFrame frame{};
  frame.rawCode = 0xABCDE1;
  frame.remoteId = 0xABCDE;
  frame.buttonCode = 1;

  TEST_ASSERT_TRUE(record.Matches(frame));
}

void TestRemoteRecordRejectsDifferentButton() {
  remotes::RemoteRecord record{};
  record.rawCode = 0xABCDE1;
  record.remoteId = 0xABCDE;
  record.buttonCode = 1;

  rf::DecodedRfFrame frame{};
  frame.rawCode = 0xABCDE2;
  frame.remoteId = 0xABCDE;
  frame.buttonCode = 2;

  TEST_ASSERT_FALSE(record.Matches(frame));
}

}  // namespace

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(TestRemoteRecordMatchesFrame);
  RUN_TEST(TestRemoteRecordRejectsDifferentButton);
  return UNITY_END();
}

