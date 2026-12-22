#include <unity.h>
#include "platform.h"
#include "power.h"

using namespace mtg;

void setUp() {}
void tearDown() {}

void test_dim_after_3min() {
  PowerManager p(0);
  TEST_ASSERT_EQUAL(PowerState::Active, p.update(179999, false));
  TEST_ASSERT_EQUAL(PowerState::Dimmed, p.update(180000, false));
}

void test_sleep_only_on_battery() {
  PowerManager usb(0);
  TEST_ASSERT_EQUAL(PowerState::Dimmed, usb.update(900000, true));
  PowerManager bat(0);
  TEST_ASSERT_EQUAL(PowerState::Sleep, bat.update(900000, false));
}

void test_deep_sleep_60min_after_sleep() {
  PowerManager p(0);
  TEST_ASSERT_EQUAL(PowerState::Sleep, p.update(900000, false));
  TEST_ASSERT_EQUAL(PowerState::Sleep, p.update(900000 + 3599999, false));
  TEST_ASSERT_EQUAL(PowerState::DeepSleep, p.update(900000 + 3600000, false));
}

void test_input_when_active_not_consumed() {
  PowerManager p(0);
  TEST_ASSERT_FALSE(p.onInput(1000));
}

void test_wake_grace_consumes_input() {
  PowerManager p(0);
  uint32_t t = 200000;
  p.update(t, false);
  TEST_ASSERT_EQUAL(PowerState::Dimmed, p.state());
  TEST_ASSERT_TRUE(p.onInput(t));
  TEST_ASSERT_EQUAL(PowerState::Active, p.state());
  TEST_ASSERT_TRUE(p.onInput(t + 499));
  TEST_ASSERT_FALSE(p.onInput(t + 500));
}

void test_backlight_percent() {
  PowerManager p(0);
  TEST_ASSERT_EQUAL_UINT8(80, p.backlightPercent(80));
  p.update(180000, false);
  TEST_ASSERT_EQUAL_UINT8(30, p.backlightPercent(80));
  TEST_ASSERT_EQUAL_UINT8(20, p.backlightPercent(20));
  p.update(900000, false);
  TEST_ASSERT_EQUAL_UINT8(0, p.backlightPercent(80));
}

void test_lipo_percent() {
  TEST_ASSERT_EQUAL_INT8(100, lipoPercent(4200));
  TEST_ASSERT_EQUAL_INT8(50, lipoPercent(3800));
  TEST_ASSERT_EQUAL_INT8(40, lipoPercent(3750));
  TEST_ASSERT_EQUAL_INT8(0, lipoPercent(3000));
  TEST_ASSERT_EQUAL_INT8(100, lipoPercent(4300));
}

void test_battery_events_once_and_rearm() {
  BatteryMonitor b;
  TEST_ASSERT_EQUAL(BatteryEvent::None, b.update(16, false));
  TEST_ASSERT_EQUAL(BatteryEvent::Warn15, b.update(15, false));
  TEST_ASSERT_EQUAL(BatteryEvent::None, b.update(14, false));
  TEST_ASSERT_EQUAL(BatteryEvent::Critical5, b.update(5, false));
  TEST_ASSERT_EQUAL(BatteryEvent::None, b.update(4, false));
  TEST_ASSERT_EQUAL(BatteryEvent::None, b.update(15, true));
  TEST_ASSERT_EQUAL(BatteryEvent::Warn15, b.update(15, false));
}

void test_battery_unknown() {
  BatteryMonitor b;
  TEST_ASSERT_EQUAL(BatteryEvent::None, b.update(-1, false));
  TEST_ASSERT_FALSE(b.showArc());
}

void test_battery_flags() {
  BatteryMonitor b;
  b.update(19, false);
  TEST_ASSERT_TRUE(b.showArc());
  TEST_ASSERT_FALSE(b.arcRed());
  b.update(15, false);
  TEST_ASSERT_TRUE(b.arcRed());
  TEST_ASSERT_FALSE(b.showChargeBanner());
  b.update(5, false);
  TEST_ASSERT_TRUE(b.showChargeBanner());
  b.update(5, true);
  TEST_ASSERT_FALSE(b.showChargeBanner());
  b.update(20, false);
  TEST_ASSERT_FALSE(b.showArc());
}

void test_policy_dim_after_custom() {
  const PowerPolicy pol{5000, true, true};
  PowerManager p(0);
  TEST_ASSERT_EQUAL(PowerState::Active, p.update(4999, false, pol));
  TEST_ASSERT_EQUAL(PowerState::Dimmed, p.update(5000, false, pol));
}

void test_policy_no_sleep() {
  const PowerPolicy pol{kDimAfterMs, false, true};
  PowerManager p(0);
  TEST_ASSERT_EQUAL(PowerState::Dimmed, p.update(kSleepAfterMs, false, pol));
  TEST_ASSERT_EQUAL(PowerState::Dimmed, p.update(kSleepAfterMs + kDeepAfterSleepMs, false, pol));
}

void test_policy_no_deep_sleep() {
  const PowerPolicy pol{kDimAfterMs, true, false};
  PowerManager p(0);
  TEST_ASSERT_EQUAL(PowerState::Sleep, p.update(kSleepAfterMs, false, pol));
  TEST_ASSERT_EQUAL(PowerState::Sleep, p.update(kSleepAfterMs + kDeepAfterSleepMs, false, pol));

  // politikken skifter, mens enheden allerede sover
  PowerManager q(0);
  TEST_ASSERT_EQUAL(PowerState::Sleep, q.update(kSleepAfterMs, false));
  TEST_ASSERT_EQUAL(PowerState::Sleep, q.update(kSleepAfterMs + kDeepAfterSleepMs, false, pol));
}

void test_wake_has_no_grace() {
  PowerManager p(0);
  uint32_t t = kSleepAfterMs;
  p.update(t, false);
  p.wake(t);
  TEST_ASSERT_EQUAL(PowerState::Active, p.state());
  TEST_ASSERT_FALSE(p.onInput(t + 1));
  // wake nulstiller tiden uden input
  p.wake(t + 1000);
  TEST_ASSERT_EQUAL(PowerState::Active, p.update(t + 1000 + kDimAfterMs - 1, false));
  TEST_ASSERT_EQUAL(PowerState::Dimmed, p.update(t + 1000 + kDimAfterMs, false));
  // wake afbryder også en igangværende grace fra et tidligere input
  TEST_ASSERT_TRUE(p.onInput(t + 1000 + kDimAfterMs));
  p.wake(t + 1000 + kDimAfterMs + 1);
  TEST_ASSERT_FALSE(p.onInput(t + 1000 + kDimAfterMs + 2));
}

// I2: USB plugged in while the screen is off turns it back on (dimmed); on battery again, the sleep
// countdown starts over from the dim.
void test_usb_wakes_from_sleep() {
  const PowerPolicy running{60000, true, false};
  PowerManager p(0);
  TEST_ASSERT_EQUAL(PowerState::Sleep, p.update(kSleepAfterMs, false, running));
  const uint32_t plug = kSleepAfterMs + 5000;
  TEST_ASSERT_EQUAL(PowerState::Dimmed, p.update(plug, true, running));
  TEST_ASSERT_EQUAL(PowerState::Dimmed, p.update(plug + kDeepAfterSleepMs, true, running));
  PowerManager q(0);
  q.update(kSleepAfterMs, false, running);
  q.update(plug, true, running);
  const uint32_t sleepAt = plug + kSleepAfterMs - running.dimAfterMs;
  TEST_ASSERT_EQUAL(PowerState::Dimmed, q.update(sleepAt - 1, false, running));
  TEST_ASSERT_EQUAL(PowerState::Sleep, q.update(sleepAt, false, running));
  // the default policy (MTG, launcher) too
  PowerManager m(0);
  m.update(kSleepAfterMs, false);
  TEST_ASSERT_EQUAL(PowerState::Dimmed, m.update(plug, true));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_dim_after_3min);
  RUN_TEST(test_sleep_only_on_battery);
  RUN_TEST(test_deep_sleep_60min_after_sleep);
  RUN_TEST(test_input_when_active_not_consumed);
  RUN_TEST(test_wake_grace_consumes_input);
  RUN_TEST(test_backlight_percent);
  RUN_TEST(test_lipo_percent);
  RUN_TEST(test_battery_events_once_and_rearm);
  RUN_TEST(test_battery_unknown);
  RUN_TEST(test_battery_flags);
  RUN_TEST(test_policy_dim_after_custom);
  RUN_TEST(test_policy_no_sleep);
  RUN_TEST(test_policy_no_deep_sleep);
  RUN_TEST(test_wake_has_no_grace);
  RUN_TEST(test_usb_wakes_from_sleep);
  return UNITY_END();
}
