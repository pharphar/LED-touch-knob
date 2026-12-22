#include <unity.h>

#include "input.h"
#include "pomodoro.h"

using namespace mtg;

void setUp() {}
void tearDown() {}

namespace {

constexpr uint32_t kMin = 60000;

Pomodoro make(uint32_t now = 0) { return Pomodoro(defaultPomoConfig(), now); }

bool hapticIs(const PomoEffects& fx, HapticEvent e) { return fx.hasHaptic && fx.haptic == e; }

// Starts the waiting period and runs it to its end; returns the time of the end.
uint32_t runPeriod(Pomodoro& p, uint32_t now) {
  p.onTap(now);
  const uint32_t end = now + p.periodMs();
  p.onTimer(end);
  return end;
}

// From Alarm: silence, then start the next period.
uint32_t finishNext(Pomodoro& p, uint32_t now) {
  p.onTap(now);
  return runPeriod(p, now);
}

void openMenuAt(Pomodoro& p, PomoItem item, uint32_t now) {
  p.onCenterHold(now);
  p.onEncoder(static_cast<int16_t>(item), now);
}

PomoEffects choose(Pomodoro& p, PomoItem item, uint32_t now) {
  openMenuAt(p, item, now);
  return p.onTap(now);
}

// The host's routing (PomoModule::onGesture) with a real GestureDetector: endPress ends the press.
struct Rig {
  Pomodoro p = make();
  GestureDetector g{110};
  void step(bool pressed, uint32_t now, int16_t x = 180, int16_t y = 180) {
    const Gesture ge = g.update(pressed, x, y, now);
    PomoEffects fx;
    switch (ge.type) {
      case GestureType::Tap: fx = p.onTap(now); break;
      case GestureType::HoldTick: fx = p.onHoldTick(now); break;
      case GestureType::CenterHold: fx = p.onCenterHold(now); break;
      case GestureType::LongPress: fx = p.onLongPress(now); break;
      case GestureType::None: break;
    }
    if (fx.endPress && pressed) g.swallowUntilRelease();
  }
  // Presses at t0 and samples every 10 ms until release at t1.
  void press(uint32_t t0, uint32_t t1, int16_t x = 180, int16_t y = 180) {
    for (uint32_t t = t0; t < t1; t += 10) step(true, t, x, y);
    step(false, t1, x, y);
  }
};

}  // namespace

void test_defaults() {
  Pomodoro p = make();
  const PomoConfig c = defaultPomoConfig();
  TEST_ASSERT_EQUAL(25, c.focusMin);
  TEST_ASSERT_EQUAL(5, c.breakMin);
  TEST_ASSERT_EQUAL(15, c.longMin);
  TEST_ASSERT_EQUAL(4, c.rounds);
  TEST_ASSERT_TRUE(c.alarm);
  TEST_ASSERT_TRUE(p.state() == PomoState::Waiting);
  TEST_ASSERT_TRUE(p.phase() == Phase::Focus);
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Timer);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin, p.remainingMs(1234));
  TEST_ASSERT_EQUAL_UINT32(25 * kMin, p.periodMs());
}

void test_start_runs_and_counts_down() {
  Pomodoro p = make();
  const PomoEffects fx = p.onTap(1000);
  TEST_ASSERT_TRUE(hapticIs(fx, HapticEvent::Select));
  TEST_ASSERT_TRUE(fx.saveDirty);
  TEST_ASSERT_TRUE(p.state() == PomoState::Running);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin - 5000, p.remainingMs(6000));
}

void test_pause_freezes_time() {
  Pomodoro p = make();
  p.onTap(0);
  const PomoEffects fx = p.onTap(10000);
  TEST_ASSERT_TRUE(hapticIs(fx, HapticEvent::Select));
  TEST_ASSERT_TRUE(fx.saveNow);
  TEST_ASSERT_TRUE(p.state() == PomoState::Paused);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin - 10000, p.remainingMs(500000));
  TEST_ASSERT_FALSE(p.onTimer(100 * kMin).wake);
}

void test_resume_continues() {
  Pomodoro p = make();
  p.onTap(0);
  p.onTap(10000);
  const PomoEffects fx = p.onTap(100000);
  TEST_ASSERT_TRUE(hapticIs(fx, HapticEvent::Select));
  TEST_ASSERT_TRUE(p.state() == PomoState::Running);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin - 15000, p.remainingMs(105000));
  TEST_ASSERT_EQUAL_UINT32(25 * kMin, p.periodMs());
}

void test_many_small_timer_calls_no_drift() {
  Pomodoro p = make();
  p.onTap(0);
  for (uint32_t t = 7; t < 25 * kMin; t += 7) TEST_ASSERT_FALSE(p.onTimer(t).wake);
  TEST_ASSERT_EQUAL_UINT32(1, p.remainingMs(25 * kMin - 1));
  TEST_ASSERT_TRUE(p.onTimer(25 * kMin).wake);
}

void test_wraparound_millis() {
  const uint32_t start = 0xFFFFFFFFu - 10000;
  Pomodoro p = make(start);
  p.onTap(start);
  TEST_ASSERT_FALSE(p.onTimer(start + 20000).wake);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin - 20000, p.remainingMs(start + 20000));
  TEST_ASSERT_TRUE(p.onTimer(start + 25 * kMin).wake);
  TEST_ASSERT_EQUAL_UINT32(5000, p.overtimeMs(start + 25 * kMin + 5000));
}

void test_period_end_alarm_and_wake() {
  Pomodoro p = make();
  p.onTap(0);
  const PomoEffects fx = p.onTimer(25 * kMin + 40);
  TEST_ASSERT_TRUE(fx.wake);
  TEST_ASSERT_TRUE(fx.alarm);
  TEST_ASSERT_TRUE(fx.saveNow);
  TEST_ASSERT_TRUE(p.state() == PomoState::Alarm);
  TEST_ASSERT_TRUE(p.phase() == Phase::Break);
  TEST_ASSERT_EQUAL_UINT32(0, p.remainingMs(26 * kMin));
  TEST_ASSERT_EQUAL_UINT32(kMin, p.overtimeMs(26 * kMin));
  TEST_ASSERT_EQUAL(1, p.completedCount());
  TEST_ASSERT_EQUAL(1, p.roundDone());
}

void test_tap_after_end_before_timer_does_not_pause() {
  Pomodoro p = make();
  p.onTap(0);
  const PomoEffects fx = p.onTap(25 * kMin + 1);
  TEST_ASSERT_TRUE(fx.wake);
  TEST_ASSERT_TRUE(p.state() == PomoState::Alarm);
  TEST_ASSERT_FALSE(p.alarmSilenced());
}

void test_first_input_in_alarm_only_silences() {
  const uint32_t end = 25 * kMin;
  for (int input = 0; input < 4; input++) {
    Pomodoro p = make();
    runPeriod(p, 0);
    PomoEffects fx;
    if (input == 0) fx = p.onTap(end + 1);
    if (input == 1) fx = p.onEncoder(1, end + 1);
    if (input == 2) fx = p.onHoldTick(end + 1);
    if (input == 3) fx = p.onCenterHold(end + 1);
    TEST_ASSERT_TRUE(p.alarmSilenced());
    TEST_ASSERT_FALSE(fx.hasHaptic);
    TEST_ASSERT_TRUE(p.state() == PomoState::Alarm);
    TEST_ASSERT_TRUE(p.screen() == PomoScreen::Timer);
  }
}

void test_second_tap_starts_next_phase() {
  Pomodoro p = make();
  const uint32_t end = runPeriod(p, 0);
  p.onTap(end + 100);
  const PomoEffects fx = p.onTap(end + 2000);
  TEST_ASSERT_TRUE(hapticIs(fx, HapticEvent::Select));
  TEST_ASSERT_TRUE(p.state() == PomoState::Running);
  TEST_ASSERT_TRUE(p.phase() == Phase::Break);
  TEST_ASSERT_EQUAL_UINT32(5 * kMin, p.remainingMs(end + 2000));
  TEST_ASSERT_EQUAL_UINT32(0, p.overtimeMs(end + 2000));
}

// I1: the press that silences the alarm ends there; releasing it is not a tap that starts the next period.
void test_silencing_press_does_not_start_next_period() {
  Rig r;
  const uint32_t end = runPeriod(r.p, 0);
  r.press(end + 1000, end + 1300);  // HoldTick at 250 ms silences, release at 300 ms
  TEST_ASSERT_TRUE(r.p.alarmSilenced());
  TEST_ASSERT_TRUE(r.p.state() == PomoState::Alarm);
  r.press(end + 5000, end + 5100);  // a new tap starts the next period
  TEST_ASSERT_TRUE(r.p.state() == PomoState::Running);
}

// I1: holding on through the silencing does not open the menu; a new hold does.
void test_menu_after_silenced_alarm() {
  Rig r;
  const uint32_t end = runPeriod(r.p, 0);
  r.press(end + 1000, end + 2500);
  TEST_ASSERT_TRUE(r.p.alarmSilenced());
  TEST_ASSERT_TRUE(r.p.screen() == PomoScreen::Timer);
  TEST_ASSERT_TRUE(r.p.state() == PomoState::Alarm);
  r.press(end + 5000, end + 6100);
  TEST_ASSERT_TRUE(r.p.screen() == PomoScreen::Menu);
}

void test_silencing_input_sets_end_press() {
  const uint32_t end = 25 * kMin;
  for (int input = 0; input < 5; input++) {
    Pomodoro p = make();
    runPeriod(p, 0);
    PomoEffects fx;
    if (input == 0) fx = p.onTap(end + 1);
    if (input == 1) fx = p.onEncoder(1, end + 1);
    if (input == 2) fx = p.onHoldTick(end + 1);
    if (input == 3) fx = p.onCenterHold(end + 1);
    if (input == 4) fx = p.onLongPress(end + 1);
    TEST_ASSERT_TRUE(fx.endPress);
    TEST_ASSERT_TRUE(p.alarmSilenced());
  }
  Pomodoro q = make();
  TEST_ASSERT_FALSE(q.onHoldTick(0).endPress);
  TEST_ASSERT_FALSE(q.onTap(0).endPress);
}

// M5: a long press outside the number silences a ringing alarm and does nothing else.
void test_long_press_only_silences() {
  Rig r;
  const uint32_t end = runPeriod(r.p, 0);
  r.press(end + 1000, end + 2000, 180, 10);  // outside the 110 px centre
  TEST_ASSERT_TRUE(r.p.alarmSilenced());
  TEST_ASSERT_TRUE(r.p.state() == PomoState::Alarm);
  const PomoEffects fx = r.p.onLongPress(end + 3000);  // silenced: nothing
  TEST_ASSERT_FALSE(fx.hasHaptic);
  TEST_ASSERT_FALSE(fx.endPress);
  TEST_ASSERT_TRUE(r.p.state() == PomoState::Alarm);
  Pomodoro w = make();
  TEST_ASSERT_FALSE(w.onLongPress(0).hasHaptic);
  TEST_ASSERT_TRUE(w.state() == PomoState::Waiting);
}

// M1: each repeat of a ringing alarm keeps the screen on, also with the alarm vibration off.
void test_alarm_repeat_wakes_screen() {
  for (int alarmOn = 0; alarmOn < 2; alarmOn++) {
    PomoConfig c = defaultPomoConfig();
    c.alarm = alarmOn != 0;
    Pomodoro p(c, 0);
    p.onTap(0);
    const uint32_t end = 25 * kMin;
    p.onTimer(end);
    int wakes = 0;
    for (uint32_t t = end + 500; t <= end + 400000; t += 500) {
      const PomoEffects fx = p.onTimer(t);
      if (fx.wake) wakes++;
      TEST_ASSERT_EQUAL(fx.wake && c.alarm, fx.alarm);
    }
    TEST_ASSERT_EQUAL(9, wakes);  // 30 s .. 270 s
  }
}

void test_alarm_repeats_every_30s_until_5min() {
  Pomodoro p = make();
  p.onTap(0);
  const uint32_t end = 25 * kMin;
  int alarms = 0;
  uint32_t last = 0;
  for (uint32_t t = end; t <= end + 400000; t += 500) {
    if (p.onTimer(t).alarm) {
      TEST_ASSERT_EQUAL_UINT32(alarms * 30000u, t - end);
      alarms++;
      last = t - end;
    }
  }
  TEST_ASSERT_EQUAL(10, alarms);
  TEST_ASSERT_EQUAL_UINT32(270000, last);
}

void test_no_repeat_after_silenced() {
  Pomodoro p = make();
  const uint32_t end = runPeriod(p, 0);
  p.onTap(end + 1000);
  TEST_ASSERT_FALSE(p.onTimer(end + 30000).alarm);
}

void test_alarm_off_still_wakes() {
  PomoConfig c = defaultPomoConfig();
  c.alarm = false;
  Pomodoro p(c, 0);
  p.onTap(0);
  const PomoEffects fx = p.onTimer(25 * kMin);
  TEST_ASSERT_TRUE(fx.wake);
  TEST_ASSERT_FALSE(fx.alarm);
  TEST_ASSERT_FALSE(p.onTimer(25 * kMin + 30000).alarm);
}

void test_long_break_after_rounds() {
  Pomodoro p = make();
  uint32_t t = runPeriod(p, 0);  // focus 1
  for (int i = 2; i <= 4; i++) {
    TEST_ASSERT_TRUE(p.phase() == Phase::Break);
    t = finishNext(p, t);  // break
    TEST_ASSERT_TRUE(p.phase() == Phase::Focus);
    t = finishNext(p, t);  // focus i
  }
  TEST_ASSERT_TRUE(p.phase() == Phase::LongBreak);
  TEST_ASSERT_EQUAL(4, p.roundDone());
  TEST_ASSERT_EQUAL_UINT32(15 * kMin, p.periodMs());
  finishNext(p, t);
  TEST_ASSERT_TRUE(p.phase() == Phase::Focus);
  TEST_ASSERT_EQUAL(0, p.roundDone());
  TEST_ASSERT_EQUAL(4, p.completedCount());
}

void test_turn_in_waiting_sets_next_length_only() {
  Pomodoro p = make();
  TEST_ASSERT_TRUE(hapticIs(p.onEncoder(5, 0), HapticEvent::Tick));
  TEST_ASSERT_EQUAL_UINT32(30 * kMin, p.remainingMs(0));
  TEST_ASSERT_EQUAL_UINT32(30 * kMin, p.periodMs());
  TEST_ASSERT_EQUAL(25, p.config().focusMin);
  TEST_ASSERT_TRUE(hapticIs(p.onEncoder(100, 0), HapticEvent::Bump));
  TEST_ASSERT_EQUAL_UINT32(90 * kMin, p.periodMs());
  TEST_ASSERT_TRUE(hapticIs(p.onEncoder(-100, 0), HapticEvent::Bump));
  TEST_ASSERT_EQUAL_UINT32(kMin, p.periodMs());
  p.onTap(0);
  TEST_ASSERT_EQUAL_UINT32(kMin, p.periodMs());
  p.onTimer(kMin);
  p.onTap(kMin);  // silence
  p.onTap(kMin);  // break
  p.onTimer(6 * kMin);
  TEST_ASSERT_TRUE(p.phase() == Phase::Focus);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin, p.periodMs());
}

void test_turn_while_running_does_nothing() {
  Pomodoro p = make();
  p.onTap(0);
  TEST_ASSERT_FALSE(p.onEncoder(3, 10).hasHaptic);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin - 10, p.remainingMs(10));
  p.onTap(20);
  TEST_ASSERT_FALSE(p.onEncoder(3, 30).hasHaptic);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin - 20, p.remainingMs(30));
}

// M2: once the alarm is silenced, turning sets the length of the next period, as in Waiting.
void test_turn_in_silenced_alarm_sets_next_length() {
  Pomodoro a = make();
  const uint32_t end = runPeriod(a, 0);
  a.onTap(end);  // silence
  TEST_ASSERT_TRUE(hapticIs(a.onEncoder(3, end), HapticEvent::Tick));
  TEST_ASSERT_EQUAL_UINT32(8 * kMin, a.periodMs());
  TEST_ASSERT_EQUAL(5, a.config().breakMin);
  TEST_ASSERT_TRUE(hapticIs(a.onEncoder(-100, end), HapticEvent::Bump));
  TEST_ASSERT_EQUAL_UINT32(kMin, a.periodMs());
  a.onEncoder(1, end);
  a.onTap(end + 10);
  TEST_ASSERT_TRUE(a.state() == PomoState::Running);
  TEST_ASSERT_TRUE(a.phase() == Phase::Break);
  TEST_ASSERT_EQUAL_UINT32(2 * kMin, a.remainingMs(end + 10));
}

void test_hold_opens_menu_and_clamps_selection() {
  Pomodoro p = make();
  TEST_ASSERT_TRUE(hapticIs(p.onHoldTick(0), HapticEvent::Tick));
  TEST_ASSERT_TRUE(hapticIs(p.onCenterHold(0), HapticEvent::Confirm));
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Menu);
  TEST_ASSERT_TRUE(p.menuItem() == PomoItem::Skip);
  TEST_ASSERT_TRUE(hapticIs(p.onEncoder(-1, 1), HapticEvent::Bump));
  TEST_ASSERT_TRUE(p.menuItem() == PomoItem::Skip);
  TEST_ASSERT_TRUE(hapticIs(p.onEncoder(1, 1), HapticEvent::Tick));
  TEST_ASSERT_TRUE(p.menuItem() == PomoItem::Stop);
  TEST_ASSERT_TRUE(hapticIs(p.onEncoder(50, 1), HapticEvent::Bump));
  TEST_ASSERT_TRUE(p.menuItem() == PomoItem::Close);
  TEST_ASSERT_TRUE(hapticIs(p.onTap(2), HapticEvent::Select));
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Timer);
  TEST_ASSERT_TRUE(p.state() == PomoState::Waiting);
}

void test_timer_runs_while_menu_open_and_end_closes_it() {
  Pomodoro p = make();
  p.onTap(0);
  p.onCenterHold(25 * kMin - 1000);
  TEST_ASSERT_TRUE(p.state() == PomoState::Running);
  TEST_ASSERT_TRUE(p.onTimer(25 * kMin).wake);
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Timer);
}

void test_menu_skip_does_not_count_focus() {
  Pomodoro p = make();
  p.onEncoder(5, 0);
  p.onTap(0);
  const PomoEffects fx = choose(p, PomoItem::Skip, 100);
  TEST_ASSERT_TRUE(fx.saveNow);
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Timer);
  TEST_ASSERT_TRUE(p.state() == PomoState::Waiting);
  TEST_ASSERT_TRUE(p.phase() == Phase::Break);
  TEST_ASSERT_EQUAL(0, p.completedCount());
  TEST_ASSERT_EQUAL(0, p.roundDone());
  choose(p, PomoItem::Skip, 200);
  TEST_ASSERT_TRUE(p.phase() == Phase::Focus);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin, p.periodMs());
}

void test_menu_skip_long_break_resets_round() {
  Pomodoro p = make();
  uint32_t t = runPeriod(p, 0);
  for (int i = 2; i <= 4; i++) t = finishNext(p, finishNext(p, t));
  TEST_ASSERT_TRUE(p.phase() == Phase::LongBreak);
  p.onTap(t);  // silence
  choose(p, PomoItem::Skip, t);
  TEST_ASSERT_TRUE(p.phase() == Phase::Focus);
  TEST_ASSERT_EQUAL(0, p.roundDone());
}

void test_menu_stop_resets_period() {
  Pomodoro p = make();
  p.onEncoder(5, 0);
  p.onTap(0);
  const PomoEffects fx = choose(p, PomoItem::Stop, 10000);
  TEST_ASSERT_TRUE(fx.saveNow);
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Timer);
  TEST_ASSERT_TRUE(p.state() == PomoState::Waiting);
  TEST_ASSERT_TRUE(p.phase() == Phase::Focus);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin, p.remainingMs(20000));
}

void test_menu_edit_focus_minutes_clamped() {
  Pomodoro p = make();
  choose(p, PomoItem::Focus, 0);
  TEST_ASSERT_TRUE(p.editing());
  TEST_ASSERT_TRUE(hapticIs(p.onEncoder(1, 1), HapticEvent::Tick));
  TEST_ASSERT_EQUAL(26, p.config().focusMin);
  TEST_ASSERT_TRUE(hapticIs(p.onEncoder(100, 1), HapticEvent::Bump));
  TEST_ASSERT_EQUAL(90, p.config().focusMin);
  p.onEncoder(-100, 1);
  TEST_ASSERT_EQUAL(1, p.config().focusMin);
  const PomoEffects fx = p.onTap(2);
  TEST_ASSERT_TRUE(fx.saveNow);
  TEST_ASSERT_FALSE(p.editing());
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Menu);
  TEST_ASSERT_EQUAL_UINT32(kMin, p.periodMs());
}

void test_menu_edit_other_values() {
  Pomodoro p = make();
  choose(p, PomoItem::Break, 0);
  p.onEncoder(2, 0);
  p.onTap(0);
  TEST_ASSERT_EQUAL(7, p.config().breakMin);
  p.onEncoder(1, 0);  // LongBreak
  p.onTap(0);
  p.onEncoder(-2, 0);
  p.onTap(0);
  TEST_ASSERT_EQUAL(13, p.config().longMin);
  p.onEncoder(1, 0);  // Rounds
  p.onTap(0);
  p.onEncoder(10, 0);
  TEST_ASSERT_EQUAL(6, p.config().rounds);
  p.onEncoder(-10, 0);
  TEST_ASSERT_EQUAL(2, p.config().rounds);
}

void test_config_change_keeps_running_length_and_override() {
  Pomodoro p = make();
  p.onTap(0);
  choose(p, PomoItem::Focus, 10);
  p.onEncoder(5, 10);
  p.onTap(10);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin, p.periodMs());
  Pomodoro q = make();
  q.onEncoder(1, 0);
  choose(q, PomoItem::Focus, 0);
  q.onEncoder(5, 0);
  TEST_ASSERT_EQUAL_UINT32(26 * kMin, q.periodMs());
}

void test_menu_toggles_reset_and_sys() {
  Pomodoro p = make();
  runPeriod(p, 0);
  p.onTap(25 * kMin);  // silence
  const uint32_t t = 25 * kMin;
  TEST_ASSERT_TRUE(choose(p, PomoItem::ResetCount, t).saveNow);
  TEST_ASSERT_EQUAL(0, p.completedCount());
  p.onEncoder(-1, t);  // Alarm
  TEST_ASSERT_TRUE(p.onTap(t).saveNow);
  TEST_ASSERT_FALSE(p.config().alarm);
  p.setSys(1, false);
  p.onEncoder(2, t);  // Brightness
  p.onTap(t);
  p.onEncoder(10, t);
  TEST_ASSERT_EQUAL(kBrightnessSteps - 1, p.brightnessStep());
  TEST_ASSERT_FALSE(p.onTap(t).saveNow);  // M3: the host saves sys, the pomo blob has no brightness
  p.onEncoder(1, t);                      // Haptics
  TEST_ASSERT_FALSE(p.onTap(t).saveNow);
  TEST_ASSERT_TRUE(p.haptics());
  p.onEncoder(-1, t);  // Brightness, closed while editing
  p.onTap(t);
  TEST_ASSERT_FALSE(p.leave(t).saveNow);
}

void test_menu_timeout() {
  Pomodoro p = make();
  p.onCenterHold(1000);
  p.onEncoder(1, 5000);
  p.onTimer(14999);
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Menu);
  TEST_ASSERT_FALSE(p.onTimer(15000).saveNow);
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Timer);
  choose(p, PomoItem::Focus, 20000);
  TEST_ASSERT_TRUE(p.onTimer(30000).saveNow);
  TEST_ASSERT_FALSE(p.editing());
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Timer);
}

void test_menu_home_sets_go_home() {
  Pomodoro p = make();
  const PomoEffects fx = choose(p, PomoItem::Home, 0);
  TEST_ASSERT_TRUE(fx.goHome);
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Timer);
}

void test_leave_pauses_running() {
  Pomodoro p = make();
  p.onTap(0);
  p.onCenterHold(500);
  const PomoEffects fx = p.leave(1000);
  TEST_ASSERT_TRUE(fx.saveNow);
  TEST_ASSERT_TRUE(p.state() == PomoState::Paused);
  TEST_ASSERT_TRUE(p.screen() == PomoScreen::Timer);
  TEST_ASSERT_EQUAL_UINT32(25 * kMin - 1000, p.remainingMs(90000));
  Pomodoro w = make();
  w.leave(0);
  TEST_ASSERT_TRUE(w.state() == PomoState::Waiting);
}

void test_leave_saves_only_when_something_changed() {
  Pomodoro w = make();
  TEST_ASSERT_FALSE(w.leave(0).saveNow);
  w.onTap(0);
  w.onTap(10);  // paused
  TEST_ASSERT_FALSE(w.leave(20).saveNow);
  choose(w, PomoItem::Focus, 30);  // a value still being edited
  TEST_ASSERT_TRUE(w.leave(40).saveNow);
}

void test_leave_after_end_does_not_fire_alarm() {
  Pomodoro p = make();
  p.onTap(0);
  const PomoEffects fx = p.leave(25 * kMin + 1);
  TEST_ASSERT_TRUE(p.state() == PomoState::Alarm);
  TEST_ASSERT_TRUE(fx.saveNow);
  TEST_ASSERT_FALSE(fx.wake);
  TEST_ASSERT_FALSE(fx.alarm);
}

void test_save_dirty_every_minute() {
  Pomodoro p = make();
  p.onTap(500);
  TEST_ASSERT_FALSE(p.onTimer(500 + kMin - 1).saveDirty);
  TEST_ASSERT_TRUE(p.onTimer(500 + kMin).saveDirty);
  TEST_ASSERT_FALSE(p.onTimer(500 + kMin + 1).saveDirty);
  TEST_ASSERT_TRUE(p.onTimer(500 + 2 * kMin).saveDirty);
  p.onTap(500 + 2 * kMin + 1);
  TEST_ASSERT_FALSE(p.onTimer(500 + 4 * kMin).saveDirty);
}

static void expectPolicy(const PowerPolicy& want, const PowerPolicy& got) {
  TEST_ASSERT_EQUAL_UINT32(want.dimAfterMs, got.dimAfterMs);
  TEST_ASSERT_EQUAL(want.sleepOnBattery, got.sleepOnBattery);
  TEST_ASSERT_EQUAL(want.deepSleepAllowed, got.deepSleepAllowed);
}

// Spec §6 + ruling B: dim after 1 min while running, no deep sleep while running or paused; the screen
// stays on only while the alarm is ringing (not silenced, overtime < 5 min), after that as Waiting (I3).
void test_power_policy_per_state() {
  Pomodoro p = make();
  expectPolicy(kDefaultPolicy, pomoPolicy(p, 0));
  p.onTap(0);
  expectPolicy(PowerPolicy{60000, true, false}, pomoPolicy(p, 1000));
  p.onTap(1000);
  TEST_ASSERT_EQUAL((int)PomoState::Paused, (int)p.state());
  expectPolicy(PowerPolicy{kDimAfterMs, true, false}, pomoPolicy(p, 2000));
}

void test_power_policy_alarm_ringing_then_not() {
  Pomodoro p = make();
  const uint32_t end = runPeriod(p, 0);
  TEST_ASSERT_EQUAL((int)PomoState::Alarm, (int)p.state());
  const PowerPolicy ringing{kDimAfterMs, false, false}, quiet = kDefaultPolicy;  // I3
  expectPolicy(ringing, pomoPolicy(p, end));
  expectPolicy(ringing, pomoPolicy(p, end + kAlarmMaxMs - 1));
  expectPolicy(quiet, pomoPolicy(p, end + kAlarmMaxMs));  // the 5 minutes have run out
  p.onTap(end + 1000);                                    // silenced
  TEST_ASSERT_EQUAL((int)PomoState::Alarm, (int)p.state());
  expectPolicy(quiet, pomoPolicy(p, end + 2000));
}

int main(int, char**) {
  UNITY_BEGIN();
  RUN_TEST(test_defaults);
  RUN_TEST(test_start_runs_and_counts_down);
  RUN_TEST(test_pause_freezes_time);
  RUN_TEST(test_resume_continues);
  RUN_TEST(test_many_small_timer_calls_no_drift);
  RUN_TEST(test_wraparound_millis);
  RUN_TEST(test_period_end_alarm_and_wake);
  RUN_TEST(test_tap_after_end_before_timer_does_not_pause);
  RUN_TEST(test_first_input_in_alarm_only_silences);
  RUN_TEST(test_second_tap_starts_next_phase);
  RUN_TEST(test_silencing_press_does_not_start_next_period);
  RUN_TEST(test_menu_after_silenced_alarm);
  RUN_TEST(test_silencing_input_sets_end_press);
  RUN_TEST(test_long_press_only_silences);
  RUN_TEST(test_alarm_repeat_wakes_screen);
  RUN_TEST(test_alarm_repeats_every_30s_until_5min);
  RUN_TEST(test_no_repeat_after_silenced);
  RUN_TEST(test_alarm_off_still_wakes);
  RUN_TEST(test_long_break_after_rounds);
  RUN_TEST(test_turn_in_waiting_sets_next_length_only);
  RUN_TEST(test_turn_while_running_does_nothing);
  RUN_TEST(test_turn_in_silenced_alarm_sets_next_length);
  RUN_TEST(test_hold_opens_menu_and_clamps_selection);
  RUN_TEST(test_timer_runs_while_menu_open_and_end_closes_it);
  RUN_TEST(test_menu_skip_does_not_count_focus);
  RUN_TEST(test_menu_skip_long_break_resets_round);
  RUN_TEST(test_menu_stop_resets_period);
  RUN_TEST(test_menu_edit_focus_minutes_clamped);
  RUN_TEST(test_menu_edit_other_values);
  RUN_TEST(test_config_change_keeps_running_length_and_override);
  RUN_TEST(test_menu_toggles_reset_and_sys);
  RUN_TEST(test_menu_timeout);
  RUN_TEST(test_menu_home_sets_go_home);
  RUN_TEST(test_leave_pauses_running);
  RUN_TEST(test_leave_saves_only_when_something_changed);
  RUN_TEST(test_leave_after_end_does_not_fire_alarm);
  RUN_TEST(test_save_dirty_every_minute);
  RUN_TEST(test_power_policy_per_state);
  RUN_TEST(test_power_policy_alarm_ringing_then_not);
  return UNITY_END();
}
