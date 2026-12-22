#include <unity.h>

#include "geometry.h"
#include "input.h"

using namespace mtg;

void setUp() {}
void tearDown() {}

static void expectType(GestureType t, const Gesture& g) { TEST_ASSERT_EQUAL((int)t, (int)g.type); }

void test_tap() {
  GestureDetector d;
  expectType(GestureType::None, d.update(true, 180, 330, 0));
  Gesture g = d.update(false, 180, 330, 200);
  expectType(GestureType::Tap, g);
  TEST_ASSERT_EQUAL(180, g.x);
  TEST_ASSERT_EQUAL(330, g.y);
}

void test_jitter_within_tolerance_is_tap() {
  GestureDetector d;
  d.update(true, 180, 330, 0);
  expectType(GestureType::None, d.update(true, 195, 330, 100));
  expectType(GestureType::Tap, d.update(false, 195, 330, 200));
}

void test_move_cancels() {
  GestureDetector d;
  d.update(true, 180, 330, 0);
  d.update(true, 210, 330, 100);
  expectType(GestureType::None, d.update(false, 210, 330, 200));
}

void test_move_cancels_even_if_returning() {
  GestureDetector d;
  d.update(true, 180, 330, 0);
  d.update(true, 210, 330, 100);
  d.update(true, 180, 330, 150);
  expectType(GestureType::None, d.update(true, 180, 330, 700));  // no long press
  expectType(GestureType::None, d.update(false, 180, 330, 800));
}

void test_long_press_once_outside_center() {
  GestureDetector d;
  d.update(true, 180, 330, 0);
  expectType(GestureType::None, d.update(true, 180, 330, 599));
  Gesture g = d.update(true, 180, 330, 600);
  expectType(GestureType::LongPress, g);
  TEST_ASSERT_EQUAL(330, g.y);
  expectType(GestureType::None, d.update(true, 180, 330, 700));
  expectType(GestureType::None, d.update(false, 180, 330, 800));
}

void test_center_hold_sequence() {
  GestureDetector d;
  d.update(true, 180, 180, 0);
  expectType(GestureType::None, d.update(true, 180, 180, kHoldTickMs - 1));
  expectType(GestureType::HoldTick, d.update(true, 180, 180, kHoldTickMs));
  expectType(GestureType::None, d.update(true, 180, 180, kHoldTickMs + 100));
  expectType(GestureType::HoldTick, d.update(true, 180, 180, 2 * kHoldTickMs));
  expectType(GestureType::HoldTick, d.update(true, 180, 180, 3 * kHoldTickMs));
  expectType(GestureType::CenterHold, d.update(true, 180, 180, kCenterHoldMs));
  expectType(GestureType::None, d.update(true, 180, 180, kCenterHoldMs + kHoldTickMs));
  expectType(GestureType::None, d.update(false, 180, 180, kCenterHoldMs + kHoldTickMs + 100));
}

void test_center_short_tap() {
  GestureDetector d;
  d.update(true, 180, 180, 0);
  expectType(GestureType::Tap, d.update(false, 180, 180, 300));
}

void test_center_release_early_is_none() {
  GestureDetector d;
  d.update(true, 180, 180, 0);
  d.update(true, 180, 180, kHoldTickMs);
  expectType(GestureType::None, d.update(false, 180, 180, kCenterHoldMs - 100));
}

void test_swallow_until_release() {
  GestureDetector d;
  d.swallowUntilRelease();
  for (uint32_t t = 0; t <= 3000; t += 100) expectType(GestureType::None, d.update(true, 180, 330, t));
  expectType(GestureType::None, d.update(false, 180, 330, 3100));
  d.update(true, 180, 330, 4000);
  expectType(GestureType::Tap, d.update(false, 180, 330, 4100));
}

void test_wraparound_time() {
  GestureDetector d;
  d.update(true, 180, 330, 0xFFFFFF00u);
  expectType(GestureType::LongPress, d.update(true, 180, 330, 0xFFFFFF00u + 600u));
}

void test_hold_ticks_progress() {
  GestureDetector d;
  TEST_ASSERT_EQUAL_UINT8(0, d.holdTicks());  // not pressed
  d.update(true, 180, 180, 0);
  TEST_ASSERT_EQUAL_UINT8(0, d.holdTicks());
  d.update(true, 180, 180, kHoldTickMs);
  TEST_ASSERT_EQUAL_UINT8(1, d.holdTicks());
  d.update(true, 180, 180, 2 * kHoldTickMs);
  TEST_ASSERT_EQUAL_UINT8(2, d.holdTicks());
  d.update(true, 180, 180, 3 * kHoldTickMs);
  TEST_ASSERT_EQUAL_UINT8(3, d.holdTicks());
  d.update(true, 180, 180, kCenterHoldMs);
  TEST_ASSERT_EQUAL_UINT8(4, d.holdTicks());  // CenterHold fired
  d.update(false, 180, 180, kCenterHoldMs + 100);
  TEST_ASSERT_EQUAL_UINT8(0, d.holdTicks());  // released
}

void test_hold_ticks_zero_outside_center() {
  GestureDetector d;
  d.update(true, 180, 330, 0);
  d.update(true, 180, 330, 1000);
  TEST_ASSERT_EQUAL_UINT8(0, d.holdTicks());
}

void test_hold_ticks_zero_after_move_cancel() {
  GestureDetector d;
  d.update(true, 180, 180, 0);
  d.update(true, 180, 180, kHoldTickMs);
  d.update(true, 180, 180, 2 * kHoldTickMs);
  TEST_ASSERT_EQUAL_UINT8(2, d.holdTicks());
  d.update(true, 210, 180, 2 * kHoldTickMs + 50);
  TEST_ASSERT_EQUAL_UINT8(0, d.holdTicks());
}

void test_hold_ticks_zero_while_swallowing() {
  GestureDetector d;
  d.update(true, 180, 180, 0);
  d.update(true, 180, 180, 2 * kHoldTickMs);
  d.swallowUntilRelease();
  TEST_ASSERT_EQUAL_UINT8(0, d.holdTicks());
  d.update(true, 180, 180, 3 * kHoldTickMs);
  TEST_ASSERT_EQUAL_UINT8(0, d.holdTicks());
}

void test_center_radius_custom() {
  // (180, 280) er 100 px fra centrum
  TEST_ASSERT_FALSE(inCenterZone(180, 280));
  TEST_ASSERT_TRUE(inCenterZone(180, 280, 110));

  GestureDetector wide(110);
  wide.update(true, 180, 280, 0);
  expectType(GestureType::HoldTick, wide.update(true, 180, 280, kHoldTickMs));

  GestureDetector std_;
  std_.update(true, 180, 280, 0);
  expectType(GestureType::None, std_.update(true, 180, 280, kHoldTickMs));
  expectType(GestureType::LongPress, std_.update(true, 180, 280, kLongPressMs));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_tap);
  RUN_TEST(test_jitter_within_tolerance_is_tap);
  RUN_TEST(test_move_cancels);
  RUN_TEST(test_move_cancels_even_if_returning);
  RUN_TEST(test_long_press_once_outside_center);
  RUN_TEST(test_center_hold_sequence);
  RUN_TEST(test_center_short_tap);
  RUN_TEST(test_center_release_early_is_none);
  RUN_TEST(test_swallow_until_release);
  RUN_TEST(test_wraparound_time);
  RUN_TEST(test_hold_ticks_progress);
  RUN_TEST(test_hold_ticks_zero_outside_center);
  RUN_TEST(test_hold_ticks_zero_after_move_cancel);
  RUN_TEST(test_hold_ticks_zero_while_swallowing);
  RUN_TEST(test_center_radius_custom);
  return UNITY_END();
}
