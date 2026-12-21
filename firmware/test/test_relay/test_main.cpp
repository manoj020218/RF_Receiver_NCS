// Relay timing (native: g++ with stub Arduino.h / gpio.h / ArduinoJson.h).
#include <unity.h>

#include "nurse/RelayService.h"
#include "../../src/nurse/RelayService.cpp"

int g_pinLevel = -1;

namespace {

// Runs the relay from t0 to t1 in 10 ms steps; returns ms the relay was on.
uint32_t OnTime(nurse::RelayService &relay, const nurse::NurseSettings &s,
                size_t openCalls, uint32_t t0, uint32_t t1) {
  uint32_t on = 0;
  for (uint32_t t = t0; t < t1; t += 10) {
    relay.Tick(s, openCalls, t);
    if (relay.IsOn()) on += 10;
  }
  return on;
}

void TestDefaultIsOnePulseOf200ms() {
  nurse::NurseSettings s{};
  TEST_ASSERT_EQUAL_INT(static_cast<int>(nurse::RelayMode::kPulse), static_cast<int>(s.relayMode));
  nurse::RelayService relay;
  relay.Begin(GPIO_NUM_7, true);
  TEST_ASSERT_EQUAL_INT(0, g_pinLevel);   // off at start
  relay.Trigger(s, 1000);
  TEST_ASSERT_TRUE(relay.IsOn());
  TEST_ASSERT_EQUAL_INT(1, g_pinLevel);
  const uint32_t on = OnTime(relay, s, 1, 1000, 5000);
  TEST_ASSERT_EQUAL_UINT32(200, on);
  TEST_ASSERT_TRUE(!relay.IsOn());
}

void TestThreePulses() {
  nurse::NurseSettings s{};
  s.pulseCount = 3;
  s.pulseMs = 500;
  s.pulseGapMs = 500;
  nurse::RelayService relay;
  relay.Begin(GPIO_NUM_7, true);
  relay.Trigger(s, 0);
  TEST_ASSERT_EQUAL_UINT32(1500, OnTime(relay, s, 1, 0, 10000));
}

void TestTimedOneMinute() {
  nurse::NurseSettings s{};
  s.relayMode = nurse::RelayMode::kTimed;
  s.onSeconds = 60;
  nurse::RelayService relay;
  relay.Begin(GPIO_NUM_7, true);
  relay.Trigger(s, 0);
  TEST_ASSERT_EQUAL_UINT32(60000, OnTime(relay, s, 1, 0, 120000));
}

void TestUntilAttendedStopsWhenNoCallsLeft() {
  nurse::NurseSettings s{};
  s.relayMode = nurse::RelayMode::kUntilAttended;
  s.onSeconds = 0;   // no limit
  nurse::RelayService relay;
  relay.Begin(GPIO_NUM_7, true);
  relay.Trigger(s, 0);
  TEST_ASSERT_EQUAL_UINT32(30000, OnTime(relay, s, 1, 0, 30000));
  relay.Tick(s, 0, 30000);
  TEST_ASSERT_TRUE(!relay.IsOn());
}

void TestUntilAttendedLimitAndRetrigger() {
  nurse::NurseSettings s{};
  s.relayMode = nurse::RelayMode::kUntilAttended;
  s.onSeconds = 10;
  nurse::RelayService relay;
  relay.Begin(GPIO_NUM_7, true);
  relay.Trigger(s, 0);
  TEST_ASSERT_EQUAL_UINT32(10000, OnTime(relay, s, 1, 0, 20000));
  relay.Trigger(s, 20000);   // overdue reminder turns it back on
  TEST_ASSERT_TRUE(relay.IsOn());
}

void TestOffModeNeverDrives() {
  nurse::NurseSettings s{};
  s.relayMode = nurse::RelayMode::kOff;
  nurse::RelayService relay;
  relay.Begin(GPIO_NUM_7, true);
  relay.Trigger(s, 0);
  TEST_ASSERT_EQUAL_UINT32(0, OnTime(relay, s, 1, 0, 5000));
}

void TestRepeatedTriggerRestartsPulse() {
  nurse::NurseSettings s{};
  nurse::RelayService relay;
  relay.Begin(GPIO_NUM_7, true);
  relay.Trigger(s, 0);
  OnTime(relay, s, 1, 0, 100);
  relay.Trigger(s, 100);   // second call 100 ms later: a full 200 ms from then
  TEST_ASSERT_EQUAL_UINT32(200, OnTime(relay, s, 2, 100, 2000));
}

}  // namespace

int main(int, char **) {
  UNITY_BEGIN();
  RUN_TEST(TestDefaultIsOnePulseOf200ms);
  RUN_TEST(TestThreePulses);
  RUN_TEST(TestTimedOneMinute);
  RUN_TEST(TestUntilAttendedStopsWhenNoCallsLeft);
  RUN_TEST(TestUntilAttendedLimitAndRetrigger);
  RUN_TEST(TestOffModeNeverDrives);
  RUN_TEST(TestRepeatedTriggerRestartsPulse);
  return UNITY_END();
}
