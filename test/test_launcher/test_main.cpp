#include <unity.h>

#include <cstdint>

#include "launcher.h"

using namespace mtg;

void setUp() {}
void tearDown() {}

static void expectSelected(const Launcher& l, AppId app) {
  TEST_ASSERT_EQUAL((int)app, (int)l.selected());
}

static void expectHaptic(const LauncherEffects& fx, HapticEvent e) {
  TEST_ASSERT_TRUE(fx.hasHaptic);
  TEST_ASSERT_EQUAL((int)e, (int)fx.haptic);
  TEST_ASSERT_FALSE(fx.open);
}

void test_starts_on_given_app() {
  expectSelected(Launcher(AppId::Mtg), AppId::Mtg);
  expectSelected(Launcher(AppId::Pomodoro), AppId::Pomodoro);
}

void test_turn_moves_one_per_detent() {
  Launcher l(AppId::Mtg);
  expectHaptic(l.onEncoder(1), HapticEvent::Tick);
  expectSelected(l, AppId::Pomodoro);
  expectHaptic(l.onEncoder(-1), HapticEvent::Tick);
  expectSelected(l, AppId::Mtg);

  LauncherEffects none = l.onEncoder(0);
  TEST_ASSERT_FALSE(none.hasHaptic);
  TEST_ASSERT_FALSE(none.open);
  expectSelected(l, AppId::Mtg);
}

void test_clamps_with_bump() {
  Launcher l(AppId::Mtg);
  expectHaptic(l.onEncoder(-1), HapticEvent::Bump);
  expectSelected(l, AppId::Mtg);

  // Flere hak end der er plads til: flyt til enden, kun Tick.
  expectHaptic(l.onEncoder(INT16_MAX), HapticEvent::Tick);
  expectSelected(l, AppId::Pomodoro);
  expectHaptic(l.onEncoder(1), HapticEvent::Bump);
  expectSelected(l, AppId::Pomodoro);

  expectHaptic(l.onEncoder(INT16_MIN), HapticEvent::Tick);
  expectSelected(l, AppId::Mtg);
}

void test_tap_opens_selected() {
  Launcher l(AppId::Pomodoro);
  LauncherEffects fx = l.onTap();
  TEST_ASSERT_TRUE(fx.open);
  TEST_ASSERT_TRUE(fx.hasHaptic);
  TEST_ASSERT_EQUAL((int)HapticEvent::Select, (int)fx.haptic);
  expectSelected(l, AppId::Pomodoro);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_starts_on_given_app);
  RUN_TEST(test_turn_moves_one_per_detent);
  RUN_TEST(test_clamps_with_bump);
  RUN_TEST(test_tap_opens_selected);
  return UNITY_END();
}
