#include <unity.h>

#include "calls/CallStateMachine.h"
#include "../../../src/calls/CallStateMachine.cpp"

namespace {

remotes::RemoteRecord MakeRemote(uint8_t slot) {
  remotes::RemoteRecord remote{};
  remote.slot = slot;
  remote.remoteId = 0xABCDE;
  remote.type = remotes::RemoteButtonType::kNurseCall;
  return remote;
}

void TestCreateCallStartsUnattended() {
  const auto call = calls::CallStateMachine::Create(MakeRemote(7), 1000, 12);

  TEST_ASSERT_TRUE(call.occupied);
  TEST_ASSERT_EQUAL_UINT8(7, call.remoteSlot);
  TEST_ASSERT_EQUAL_UINT16(1, call.pressCount);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(calls::CallStatus::kActiveUnattended),
                        static_cast<int>(call.status));
}

void TestRepeatIncrementsCounter() {
  auto call = calls::CallStateMachine::Create(MakeRemote(7), 1000, 12);
  calls::CallStateMachine::ApplyRepeat(call, 1500);

  TEST_ASSERT_EQUAL_UINT16(2, call.pressCount);
  TEST_ASSERT_EQUAL_UINT32(1500, call.lastPressedAtMs);
}

void TestAttendCalculatesResponseTime() {
  auto call = calls::CallStateMachine::Create(MakeRemote(7), 1000, 12);
  calls::CallStateMachine::Attend(call, 2500);

  TEST_ASSERT_EQUAL_INT(static_cast<int>(calls::CallStatus::kAttended),
                        static_cast<int>(call.status));
  TEST_ASSERT_EQUAL_UINT32(1500, call.responseDurationMs);
}

}  // namespace

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(TestCreateCallStartsUnattended);
  RUN_TEST(TestRepeatIncrementsCounter);
  RUN_TEST(TestAttendCalculatesResponseTime);
  return UNITY_END();
}

