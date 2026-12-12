#include <unity.h>

#include <cstdio>

#include "calls/CallStateMachine.h"
#include "../../src/calls/CallStateMachine.cpp"

namespace {

remotes::RemoteRecord MakeRemote(uint8_t slot) {
  remotes::RemoteRecord remote{};
  remote.slot = slot;
  remote.remoteId = 0xABCDE;
  remote.type = remotes::RemoteButtonType::kNurseCall;
  return remote;
}

void TestCreateCallStartsUnattended() {
  const auto call = calls::CallStateMachine::Create(MakeRemote(7), 1000, 1765500000UL, 12);

  TEST_ASSERT_TRUE(call.occupied);
  TEST_ASSERT_EQUAL_UINT8(7, call.remoteSlot);
  TEST_ASSERT_EQUAL_UINT16(1, call.pressCount);
  TEST_ASSERT_EQUAL_INT(static_cast<int>(calls::CallStatus::kActiveUnattended),
                        static_cast<int>(call.status));
}

void TestRepeatIncrementsCounter() {
  auto call = calls::CallStateMachine::Create(MakeRemote(7), 1000, 1765500000UL, 12);
  calls::CallStateMachine::ApplyRepeat(call, 1500, 1765500001UL);

  TEST_ASSERT_EQUAL_UINT16(2, call.pressCount);
  TEST_ASSERT_EQUAL_UINT32(1500, call.lastPressedAtMs);
  TEST_ASSERT_EQUAL_UINT32(1765500001UL, call.lastPressedEpoch);
}

void TestCreateCopiesBedAndWard() {
  auto remote = MakeRemote(3);
  std::snprintf(remote.bedId, sizeof(remote.bedId), "%s", "12");
  std::snprintf(remote.wardId, sizeof(remote.wardId), "%s", "ICU");
  const auto call = calls::CallStateMachine::Create(remote, 0, 1765500000UL, 1);
  TEST_ASSERT_EQUAL_STRING("12", call.bedId);
  TEST_ASSERT_EQUAL_STRING("ICU", call.wardId);
  TEST_ASSERT_EQUAL_UINT32(1765500000UL, call.createdEpoch);
  TEST_ASSERT_EQUAL_STRING("CALL-03-00000001", call.callId);
}

void TestAttendMethodNames() {
  TEST_ASSERT_EQUAL_STRING("hold", calls::AttendMethodName(calls::AttendMethod::kHold));
  TEST_ASSERT_EQUAL_STRING("app", calls::AttendMethodName(calls::AttendMethod::kApp));
}

void TestAttendCalculatesResponseTime() {
  auto call = calls::CallStateMachine::Create(MakeRemote(7), 1000, 1765500000UL, 12);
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
  RUN_TEST(TestCreateCopiesBedAndWard);
  RUN_TEST(TestAttendMethodNames);
  return UNITY_END();
}

