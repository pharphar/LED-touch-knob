#include <unity.h>
#include "app.h"
#include "geometry.h"
using namespace mtg;

static App* app = nullptr;
static SavedData saved;

void setUp() {
  saved = defaultSaved();
  delete app;
  app = new App(saved, 0);
  app->startGameForTest(makeConfig(Format::Commander, 4), 0);
}
void tearDown() {}

// Seat positions for 4 players (angle 0 = bottom, clockwise on screen).
static const int16_t kSeatX[4] = {180, 20, 180, 340};
static const int16_t kSeatY[4] = {340, 180, 20, 180};

static bool hasHaptic(const Effects& e, HapticEvent h) {
  for (uint8_t i = 0; i < e.hapticCount; i++)
    if (e.haptics[i] == h) return true;
  return false;
}
static uint8_t countHaptic(const Effects& e, HapticEvent h) {
  uint8_t n = 0;
  for (uint8_t i = 0; i < e.hapticCount; i++)
    if (e.haptics[i] == h) n++;
  return n;
}
static Effects tapSeat(uint8_t s, uint32_t t) { return app->onTap(kSeatX[s], kSeatY[s], t); }

// Ring tap position for counter idx in Detail for detailSeat ds (4 counters).
static Effects tapDetailCounter(uint8_t ds, uint8_t idx, uint32_t t) {
  uint8_t pos = static_cast<uint8_t>((ds + idx) % 4);  // ring with offset seatAngle(ds), 4 sectors
  return app->onTap(kSeatX[pos], kSeatY[pos], t);
}

void test_constructor_screens() {
  SavedData d = defaultSaved();
  d.hasGame = false;
  App a(d, 0);
  TEST_ASSERT_EQUAL(Screen::Setup, a.screen());
  d.hasGame = true;
  d.game = newGame(makeConfig(Format::Standard, 2));
  App b(d, 0);
  TEST_ASSERT_EQUAL(Screen::Boot, b.screen());
  TEST_ASSERT_EQUAL_INT8(-1, b.selectedSeat());
  TEST_ASSERT_FALSE(b.pending().hasTarget());
}

void test_tap_selects_seat() {
  Effects e = app->onTap(180, 340, 10);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_EQUAL_INT8(0, app->selectedSeat());
  TEST_ASSERT_EQUAL_UINT8(1, e.hapticCount);
  TEST_ASSERT_EQUAL(HapticEvent::Select, e.haptics[0]);
  TEST_ASSERT_TRUE(e.redraw);
  TEST_ASSERT_TRUE(app->pending().hasTarget());
  TEST_ASSERT_EQUAL(CounterKind::Life, app->pending().target().kind);
  TEST_ASSERT_EQUAL_UINT8(0, app->pending().target().player);
}

void test_encoder_without_selection_ignored() {
  Effects e = app->onEncoder(-3, 10);
  TEST_ASSERT_EQUAL_INT16(40, app->game().p[0].life);
  TEST_ASSERT_EQUAL_UINT8(0, e.hapticCount);
  TEST_ASSERT_FALSE(e.redraw);
  TEST_ASSERT_EQUAL_INT16(0, app->pending().value());
}

void test_encoder_then_commit_after_2s() {
  tapSeat(0, 0);
  Effects e = app->onEncoder(-3, 100);
  TEST_ASSERT_EQUAL_INT16(-3, app->pending().value());
  TEST_ASSERT_EQUAL_INT16(40, app->game().p[0].life);
  TEST_ASSERT_EQUAL_UINT8(1, e.hapticCount);
  TEST_ASSERT_EQUAL(HapticEvent::Tick, e.haptics[0]);
  TEST_ASSERT_TRUE(e.redraw);
  e = app->onTimer(2099);
  TEST_ASSERT_EQUAL_INT16(40, app->game().p[0].life);
  TEST_ASSERT_FALSE(e.saveDirty);
  e = app->onTimer(2100);
  TEST_ASSERT_EQUAL_INT16(37, app->game().p[0].life);
  TEST_ASSERT_TRUE(e.saveDirty);
  TEST_ASSERT_TRUE(e.redraw);
  TEST_ASSERT_EQUAL_INT16(0, app->pending().value());
}

void test_switch_target_commits_pending_first() {
  tapSeat(0, 0);
  app->onEncoder(-2, 10);
  Effects e = tapSeat(1, 20);
  TEST_ASSERT_EQUAL_INT16(38, app->game().p[0].life);
  TEST_ASSERT_EQUAL_INT8(1, app->selectedSeat());
  TEST_ASSERT_EQUAL_UINT8(1, app->pending().target().player);
  TEST_ASSERT_EQUAL_INT16(0, app->pending().value());
  TEST_ASSERT_TRUE(e.saveDirty);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Select));
}

void test_tap_same_seat_keeps_pending() {
  tapSeat(0, 0);
  app->onEncoder(-2, 10);
  Effects e = tapSeat(0, 20);
  TEST_ASSERT_EQUAL_INT16(-2, app->pending().value());
  TEST_ASSERT_EQUAL_INT16(40, app->game().p[0].life);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Select));
}

void test_encoder_burst_clamps_at_floor() {
  app->onLongPress(kSeatX[0], kSeatY[0], 0);
  TEST_ASSERT_EQUAL(Screen::Detail, app->screen());
  TEST_ASSERT_EQUAL_UINT8(0, app->detailCounter());
  Effects e = app->onEncoder(-5, 10);
  TEST_ASSERT_EQUAL_INT16(0, app->pending().value());
  TEST_ASSERT_EQUAL_UINT8(1, e.hapticCount);
  TEST_ASSERT_EQUAL(HapticEvent::Bump, e.haptics[0]);
  TEST_ASSERT_FALSE(e.redraw);
  e = app->onEncoder(12, 20);
  TEST_ASSERT_EQUAL_INT16(12, app->pending().value());
  TEST_ASSERT_EQUAL_UINT8(1, e.hapticCount);
  TEST_ASSERT_EQUAL(HapticEvent::Tick, e.haptics[0]);
}

void test_encoder_partial_then_bump() {
  tapSeat(0, 0);
  // life 40; push to 998 then +3 → accepts 1 then bumps at 999
  app->onEncoder(958, 10);
  TEST_ASSERT_EQUAL_INT16(958, app->pending().value());
  Effects e = app->onEncoder(3, 20);
  TEST_ASSERT_EQUAL_INT16(959, app->pending().value());
  TEST_ASSERT_EQUAL_UINT8(1, countHaptic(e, HapticEvent::Tick));
  TEST_ASSERT_EQUAL_UINT8(1, countHaptic(e, HapticEvent::Bump));
}

void test_commander_damage_double_haptic() {
  app->onLongPress(kSeatX[0], kSeatY[0], 0);
  Effects e = tapDetailCounter(0, 1, 10);
  TEST_ASSERT_EQUAL_UINT8(1, app->detailCounter());
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Select));
  TEST_ASSERT_EQUAL(CounterKind::Commander, app->pending().target().kind);
  TEST_ASSERT_EQUAL_UINT8(1, app->pending().target().source);
  app->onEncoder(3, 20);
  e = app->onTimer(2020);
  TEST_ASSERT_EQUAL_INT16(37, app->game().p[0].life);
  TEST_ASSERT_EQUAL_UINT8(3, app->game().p[0].cmd[1]);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Double));
  TEST_ASSERT_TRUE(e.saveDirty);
}

void test_lethal_haptic_on_poison_10() {
  app->onLongPress(kSeatX[0], kSeatY[0], 0);
  app->onEncoder(10, 10);
  Effects e = app->onTimer(2010);
  TEST_ASSERT_EQUAL_UINT8(10, app->game().p[0].poison);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Lethal));
  TEST_ASSERT_FALSE(hasHaptic(e, HapticEvent::Double));
}

void test_detail_timeout_5s() {
  app->onLongPress(kSeatX[0], kSeatY[0], 0);
  app->onEncoder(1, 1000);
  app->onTimer(3000);  // commit pending; not input
  Effects e = app->onTimer(5999);
  TEST_ASSERT_EQUAL(Screen::Detail, app->screen());
  e = app->onTimer(6000);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_TRUE(e.redraw);
  TEST_ASSERT_EQUAL_INT8(0, app->selectedSeat());
  TEST_ASSERT_EQUAL(CounterKind::Life, app->pending().target().kind);
  TEST_ASSERT_EQUAL_UINT8(0, app->pending().target().player);
  TEST_ASSERT_EQUAL_UINT8(1, app->game().p[0].poison);
}

void test_detail_center_tap_returns_to_table() {
  app->onLongPress(kSeatX[2], kSeatY[2], 0);
  TEST_ASSERT_EQUAL_UINT8(2, app->detailSeat());
  app->onEncoder(2, 10);
  Effects e = app->onTap(180, 180, 20);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_EQUAL_UINT8(2, app->game().p[2].poison);
  TEST_ASSERT_EQUAL_INT8(2, app->selectedSeat());
  TEST_ASSERT_EQUAL(CounterKind::Life, app->pending().target().kind);
  TEST_ASSERT_EQUAL_UINT8(2, app->pending().target().player);
  TEST_ASSERT_TRUE(e.redraw);
}

void test_detail_counter_count() {
  TEST_ASSERT_EQUAL_UINT8(4, app->detailCounterCount());
  app->startGameForTest(makeConfig(Format::Standard, 2), 0);
  TEST_ASSERT_EQUAL_UINT8(1, app->detailCounterCount());
}

void test_detail_target_sources() {
  app->onLongPress(kSeatX[2], kSeatY[2], 0);
  TEST_ASSERT_EQUAL_UINT8(2, app->detailSeat());
  Target t0 = app->detailTarget(0);
  TEST_ASSERT_EQUAL(CounterKind::Poison, t0.kind);
  TEST_ASSERT_EQUAL_UINT8(2, t0.player);
  Target t1 = app->detailTarget(1);
  TEST_ASSERT_EQUAL(CounterKind::Commander, t1.kind);
  TEST_ASSERT_EQUAL_UINT8(2, t1.player);
  TEST_ASSERT_EQUAL_UINT8(3, t1.source);
  TEST_ASSERT_EQUAL_UINT8(1, app->detailTarget(3).source);
}

void test_undo_discards_pending_then_pops() {
  tapSeat(0, 0);
  app->onEncoder(-2, 10);
  app->onTimer(2010);
  TEST_ASSERT_EQUAL_INT16(38, app->game().p[0].life);
  app->onEncoder(-1, 3000);
  Effects e = app->undo(3010);
  TEST_ASSERT_EQUAL_INT16(0, app->pending().value());
  TEST_ASSERT_EQUAL_INT16(38, app->game().p[0].life);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Bump));
  TEST_ASSERT_FALSE(e.saveDirty);
  e = app->undo(3020);
  TEST_ASSERT_EQUAL_INT16(40, app->game().p[0].life);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Bump));
  TEST_ASSERT_TRUE(e.saveDirty);
  e = app->undo(3030);
  TEST_ASSERT_EQUAL_INT16(40, app->game().p[0].life);
  TEST_ASSERT_EQUAL_UINT8(0, e.hapticCount);
  TEST_ASSERT_FALSE(e.redraw);
}

void test_undo_history_depth_30() {
  tapSeat(0, 0);
  for (int i = 0; i < 31; i++) {
    app->onEncoder(-1, 10);
    app->flush(20);
  }
  TEST_ASSERT_EQUAL_INT16(9, app->game().p[0].life);
  for (int i = 0; i < 30; i++) {
    Effects e = app->undo(30);
    TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Bump));
  }
  TEST_ASSERT_EQUAL_INT16(39, app->game().p[0].life);
  Effects e = app->undo(40);
  TEST_ASSERT_EQUAL_UINT8(0, e.hapticCount);
  TEST_ASSERT_EQUAL_INT16(39, app->game().p[0].life);
}

void test_flush_commits_and_saves_now() {
  tapSeat(0, 0);
  app->onEncoder(-1, 10);
  Effects e = app->flush(20);
  TEST_ASSERT_EQUAL_INT16(39, app->game().p[0].life);
  TEST_ASSERT_TRUE(e.saveNow);
  TEST_ASSERT_TRUE(e.saveDirty);
}

void test_effects_haptic_cap_and_tick_dedupe() {
  Effects e;
  e.haptic(HapticEvent::Tick);
  e.haptic(HapticEvent::Tick);
  TEST_ASSERT_EQUAL_UINT8(1, e.hapticCount);
  e.haptic(HapticEvent::Bump);
  e.haptic(HapticEvent::Select);
  e.haptic(HapticEvent::Double);
  e.haptic(HapticEvent::Lethal);
  // cap 4, ordered by priority; the lowest (Tick) is dropped
  TEST_ASSERT_EQUAL_UINT8(4, e.hapticCount);
  TEST_ASSERT_EQUAL(HapticEvent::Lethal, e.haptics[0]);
  TEST_ASSERT_EQUAL(HapticEvent::Double, e.haptics[1]);
  TEST_ASSERT_EQUAL(HapticEvent::Select, e.haptics[2]);
  TEST_ASSERT_EQUAL(HapticEvent::Bump, e.haptics[3]);
  e.haptic(HapticEvent::Tick);  // lower than everything kept: dropped
  TEST_ASSERT_EQUAL(HapticEvent::Bump, e.haptics[3]);
}

void test_effects_haptic_priority_order() {
  Effects e;
  e.haptic(HapticEvent::Tick);
  e.haptic(HapticEvent::Bump);
  e.haptic(HapticEvent::Select);
  e.haptic(HapticEvent::Bump);  // duplicate skipped
  TEST_ASSERT_EQUAL_UINT8(3, e.hapticCount);
  TEST_ASSERT_EQUAL(HapticEvent::Select, e.haptics[0]);
  e.haptic(HapticEvent::Confirm);
  e.haptic(HapticEvent::Warn);  // full: Tick dropped
  TEST_ASSERT_EQUAL_UINT8(4, e.hapticCount);
  TEST_ASSERT_EQUAL(HapticEvent::Warn, e.haptics[0]);
  TEST_ASSERT_EQUAL(HapticEvent::Confirm, e.haptics[1]);
  TEST_ASSERT_EQUAL(HapticEvent::Select, e.haptics[2]);
  TEST_ASSERT_EQUAL(HapticEvent::Bump, e.haptics[3]);
  e.haptic(HapticEvent::Lethal);
  e.haptic(HapticEvent::Double);
  TEST_ASSERT_EQUAL(HapticEvent::Lethal, e.haptics[0]);
  TEST_ASSERT_EQUAL(HapticEvent::Double, e.haptics[1]);
  TEST_ASSERT_EQUAL(HapticEvent::Warn, e.haptics[2]);
  TEST_ASSERT_EQUAL(HapticEvent::Confirm, e.haptics[3]);
}

void test_lethal_haptic_first_when_tapping_other_counter() {
  app->onLongPress(kSeatX[0], kSeatY[0], 0);  // Detail seat 0, poison
  app->onEncoder(9, 10);
  app->flush(20);
  TEST_ASSERT_EQUAL_UINT8(9, app->game().p[0].poison);
  app->onEncoder(1, 100);
  Effects e = tapDetailCounter(0, 1, 500);  // another counter within 2 s
  TEST_ASSERT_EQUAL_UINT8(10, app->game().p[0].poison);
  TEST_ASSERT_EQUAL(HapticEvent::Lethal, e.haptics[0]);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Select));
}

void test_lethal_haptic_first_on_commander_21() {
  app->onLongPress(kSeatX[0], kSeatY[0], 0);
  tapDetailCounter(0, 1, 10);
  app->onEncoder(20, 20);
  app->flush(30);
  app->onEncoder(1, 40);
  Effects e = app->onTimer(2040);
  TEST_ASSERT_EQUAL_UINT8(21, app->game().p[0].cmd[1]);
  TEST_ASSERT_EQUAL(HapticEvent::Lethal, e.haptics[0]);
  TEST_ASSERT_EQUAL(HapticEvent::Double, e.haptics[1]);
}

void test_to_saved_roundtrip() {
  tapSeat(0, 0);
  app->onEncoder(-5, 10);
  app->flush(20);
  SavedData d = app->toSaved();
  TEST_ASSERT_TRUE(d.hasGame);
  TEST_ASSERT_EQUAL_INT16(35, d.game.p[0].life);
  TEST_ASSERT_EQUAL(Format::Commander, d.lastConfig.format);
  TEST_ASSERT_EQUAL_UINT8(4, d.lastConfig.players);
  TEST_ASSERT_EQUAL_UINT8(saved.settings.brightnessStep, d.settings.brightnessStep);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_constructor_screens);
  RUN_TEST(test_tap_selects_seat);
  RUN_TEST(test_encoder_without_selection_ignored);
  RUN_TEST(test_encoder_then_commit_after_2s);
  RUN_TEST(test_switch_target_commits_pending_first);
  RUN_TEST(test_tap_same_seat_keeps_pending);
  RUN_TEST(test_encoder_burst_clamps_at_floor);
  RUN_TEST(test_encoder_partial_then_bump);
  RUN_TEST(test_commander_damage_double_haptic);
  RUN_TEST(test_lethal_haptic_on_poison_10);
  RUN_TEST(test_detail_timeout_5s);
  RUN_TEST(test_detail_center_tap_returns_to_table);
  RUN_TEST(test_detail_counter_count);
  RUN_TEST(test_detail_target_sources);
  RUN_TEST(test_undo_discards_pending_then_pops);
  RUN_TEST(test_undo_history_depth_30);
  RUN_TEST(test_flush_commits_and_saves_now);
  RUN_TEST(test_effects_haptic_cap_and_tick_dedupe);
  RUN_TEST(test_effects_haptic_priority_order);
  RUN_TEST(test_lethal_haptic_first_when_tapping_other_counter);
  RUN_TEST(test_lethal_haptic_first_on_commander_21);
  RUN_TEST(test_to_saved_roundtrip);
  int r = UNITY_END();
  delete app;
  return r;
}
