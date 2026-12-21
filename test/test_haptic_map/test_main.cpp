#include <unity.h>
#include "haptic_map.h"

using namespace mtg;

void setUp() {}
void tearDown() {}

void test_effect_ids() {
  TEST_ASSERT_EQUAL_UINT8(24, effectId(HapticEvent::Tick));
  TEST_ASSERT_EQUAL_UINT8(4, effectId(HapticEvent::Select));
  TEST_ASSERT_EQUAL_UINT8(10, effectId(HapticEvent::Double));
  TEST_ASSERT_EQUAL_UINT8(7, effectId(HapticEvent::Bump));
  TEST_ASSERT_EQUAL_UINT8(1, effectId(HapticEvent::Confirm));
  TEST_ASSERT_EQUAL_UINT8(47, effectId(HapticEvent::Lethal));
  TEST_ASSERT_EQUAL_UINT8(12, effectId(HapticEvent::Warn));
}

void test_duration_hints() {
  TEST_ASSERT_EQUAL_UINT16(400, durationHintMs(HapticEvent::Lethal));
  TEST_ASSERT_EQUAL_UINT16(0, durationHintMs(HapticEvent::Tick));
}

void test_disabled_plays_nothing() {
  const HapticEvent all[] = {HapticEvent::Tick,    HapticEvent::Select, HapticEvent::Double,
                             HapticEvent::Bump,    HapticEvent::Confirm, HapticEvent::Lethal,
                             HapticEvent::Warn};
  for (HapticEvent e : all) {
    TEST_ASSERT_FALSE(shouldPlay(e, false, false));
    TEST_ASSERT_FALSE(shouldPlay(e, false, true));
  }
}

void test_tick_dropped_when_busy() {
  TEST_ASSERT_FALSE(shouldPlay(HapticEvent::Tick, true, true));
  TEST_ASSERT_TRUE(shouldPlay(HapticEvent::Tick, true, false));
}

void test_select_plays_when_busy() {
  TEST_ASSERT_TRUE(shouldPlay(HapticEvent::Select, true, true));
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_effect_ids);
  RUN_TEST(test_duration_hints);
  RUN_TEST(test_disabled_plays_nothing);
  RUN_TEST(test_tick_dropped_when_busy);
  RUN_TEST(test_select_plays_when_busy);
  return UNITY_END();
}
