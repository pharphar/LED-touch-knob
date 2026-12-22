#include <unity.h>
#include "app.h"
#include "geometry.h"
#include "persist.h"
using namespace mtg;

static App* app = nullptr;

// Seat positions for 4 players (angle 0 = bottom, clockwise on screen).
static const int16_t kSeatX[4] = {180, 20, 180, 340};
static const int16_t kSeatY[4] = {340, 180, 20, 180};

void setUp() {
  delete app;
  app = new App(defaultSaved(), 0);
  app->startGameForTest(makeConfig(Format::Commander, 4), 0);
}
void tearDown() {}

static bool hasHaptic(const Effects& e, HapticEvent h) {
  for (uint8_t i = 0; i < e.hapticCount; i++)
    if (e.haptics[i] == h) return true;
  return false;
}
static Effects tapSeat(uint8_t s, uint32_t t) { return app->onTap(kSeatX[s], kSeatY[s], t); }
static Effects tapCenter(uint32_t t) { return app->onTap(180, 180, t); }
static void openMenu(uint32_t t) { app->onCenterHold(t); }
static Effects chooseMenu(MenuItem item, uint32_t t) {
  openMenu(t);
  app->onEncoder(static_cast<int16_t>(item), t);
  TEST_ASSERT_EQUAL(item, app->menuItem());
  return app->onTap(0, 0, t);
}

static SavedData savedWithGame() {
  SavedData d = defaultSaved();
  d.hasGame = true;
  d.lastConfig = makeConfig(Format::Standard, 2);
  d.game = newGame(d.lastConfig);
  d.game.p[0].life = 13;
  d.game.p[1].life = 7;
  return d;
}

void test_boot_when_saved_game() {
  App a(savedWithGame(), 0);
  TEST_ASSERT_EQUAL(Screen::Boot, a.screen());
  TEST_ASSERT_TRUE(a.bootContinueSelected());
  Effects e = a.onTap(5, 5, 10);
  TEST_ASSERT_EQUAL(Screen::Table, a.screen());
  TEST_ASSERT_EQUAL_INT16(13, a.game().p[0].life);
  TEST_ASSERT_EQUAL_INT16(7, a.game().p[1].life);
  TEST_ASSERT_EQUAL_INT8(-1, a.selectedSeat());
  TEST_ASSERT_FALSE(a.pending().hasTarget());
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Select));
  TEST_ASSERT_TRUE(e.redraw);
}

void test_boot_new_game_goes_to_setup() {
  App a(savedWithGame(), 0);
  Effects e = a.onEncoder(1, 10);
  TEST_ASSERT_FALSE(a.bootContinueSelected());
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Tick));
  e = a.onEncoder(1, 20);  // no wrap
  TEST_ASSERT_FALSE(a.bootContinueSelected());
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Bump));
  a.onTap(0, 0, 30);
  TEST_ASSERT_EQUAL(Screen::Setup, a.screen());
  TEST_ASSERT_EQUAL(SetupStep::SameAsLast, a.setupStep());
  TEST_ASSERT_TRUE(a.setupSameSelected());
}

void test_setup_when_no_game() {
  App a(defaultSaved(), 0);
  TEST_ASSERT_EQUAL(Screen::Setup, a.screen());
  TEST_ASSERT_EQUAL(SetupStep::SameAsLast, a.setupStep());
  TEST_ASSERT_TRUE(a.setupSameSelected());
}

void test_setup_same_as_last_one_tap() {
  SavedData d = defaultSaved();
  App a(d, 0);
  Effects e = a.onTap(0, 0, 10);
  TEST_ASSERT_EQUAL(Screen::Table, a.screen());
  TEST_ASSERT_EQUAL(d.lastConfig.format, a.game().config.format);
  TEST_ASSERT_EQUAL_UINT8(d.lastConfig.players, a.game().config.players);
  TEST_ASSERT_EQUAL_UINT8(d.lastConfig.startLife, a.game().config.startLife);
  TEST_ASSERT_EQUAL_INT16(40, a.game().p[3].life);
  TEST_ASSERT_TRUE(e.saveNow);
  TEST_ASSERT_FALSE(a.newGameUndoVisible(10));  // no previous game
}

void test_setup_custom_flow() {
  App a(defaultSaved(), 0);
  a.onEncoder(1, 10);
  TEST_ASSERT_FALSE(a.setupSameSelected());
  a.onTap(0, 0, 20);
  TEST_ASSERT_EQUAL(SetupStep::Format, a.setupStep());
  TEST_ASSERT_EQUAL(Format::Commander, a.draftConfig().format);
  a.onEncoder(1, 30);
  TEST_ASSERT_EQUAL(Format::Custom, a.draftConfig().format);
  a.onTap(0, 0, 40);
  TEST_ASSERT_EQUAL(SetupStep::CustomLife, a.setupStep());
  TEST_ASSERT_EQUAL_UINT8(20, a.draftConfig().startLife);
  a.onEncoder(-5, 50);
  TEST_ASSERT_EQUAL_UINT8(15, a.draftConfig().startLife);
  a.onTap(0, 0, 60);
  TEST_ASSERT_EQUAL(SetupStep::Players, a.setupStep());
  TEST_ASSERT_EQUAL_UINT8(4, a.draftConfig().players);
  a.onEncoder(-1, 70);
  TEST_ASSERT_EQUAL_UINT8(3, a.draftConfig().players);
  Effects e = a.onTap(0, 0, 80);
  TEST_ASSERT_EQUAL(Screen::Table, a.screen());
  TEST_ASSERT_EQUAL(Format::Custom, a.game().config.format);
  TEST_ASSERT_EQUAL_UINT8(15, a.game().config.startLife);
  TEST_ASSERT_EQUAL_UINT8(3, a.game().config.players);
  TEST_ASSERT_EQUAL_INT16(15, a.game().p[2].life);
  TEST_ASSERT_TRUE(e.saveNow);
  TEST_ASSERT_EQUAL(Format::Custom, a.toSaved().lastConfig.format);
}

void test_setup_selection_clamps() {
  App a(defaultSaved(), 0);
  a.onEncoder(1, 0);
  a.onTap(0, 0, 0);
  Effects e = a.onEncoder(5, 0);  // Commander -> Custom, then blocked
  TEST_ASSERT_EQUAL(Format::Custom, a.draftConfig().format);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Tick));
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Bump));
  a.onTap(0, 0, 0);
  a.onEncoder(200, 0);
  TEST_ASSERT_EQUAL_UINT8(99, a.draftConfig().startLife);
  a.onEncoder(-200, 0);
  TEST_ASSERT_EQUAL_UINT8(1, a.draftConfig().startLife);
  a.onTap(0, 0, 0);
  a.onEncoder(5, 0);
  TEST_ASSERT_EQUAL_UINT8(4, a.draftConfig().players);
  e = a.onEncoder(-5, 0);
  TEST_ASSERT_EQUAL_UINT8(2, a.draftConfig().players);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Bump));
}

void test_center_hold_opens_menu_and_commits() {
  tapSeat(0, 0);
  app->onEncoder(-2, 10);
  Effects e = app->onCenterHold(20);
  TEST_ASSERT_EQUAL_INT16(38, app->game().p[0].life);
  TEST_ASSERT_EQUAL(Screen::Menu, app->screen());
  TEST_ASSERT_EQUAL(MenuItem::Undo, app->menuItem());
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Confirm));
  TEST_ASSERT_TRUE(e.redraw);
}

void test_hold_tick_in_table() {
  Effects e = app->onHoldTick(10);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Tick));
  TEST_ASSERT_TRUE(e.redraw);
}

void test_menu_undo_returns_to_table() {
  tapSeat(0, 0);
  app->onEncoder(-2, 10);
  Effects e = chooseMenu(MenuItem::Undo, 20);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_EQUAL_INT16(40, app->game().p[0].life);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Bump));
  TEST_ASSERT_EQUAL(CounterKind::Life, app->pending().target().kind);
  TEST_ASSERT_EQUAL_UINT8(0, app->pending().target().player);
}

void test_menu_close_returns_to_table() {
  chooseMenu(MenuItem::Close, 20);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_FALSE(app->pending().hasTarget());
}

void test_menu_home_goes_home_and_commits_pending() {
  tapSeat(0, 0);
  app->onEncoder(-2, 10);
  TEST_ASSERT_EQUAL_INT16(-2, app->pending().value());
  Effects e = chooseMenu(MenuItem::Home, 20);
  TEST_ASSERT_TRUE(e.goHome);
  TEST_ASSERT_TRUE(e.saveNow);
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Select));
  TEST_ASSERT_EQUAL_INT16(38, app->game().p[0].life);
  TEST_ASSERT_EQUAL_INT16(0, app->pending().value());
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  // Only Home asks the host to leave the app.
  TEST_ASSERT_FALSE(chooseMenu(MenuItem::Close, 30).goHome);
}

void test_set_settings_applies() {
  app->setSettings(Settings{4, false});
  TEST_ASSERT_EQUAL_UINT8(4, app->settings().brightnessStep);
  TEST_ASSERT_FALSE(app->settings().haptics);
  chooseMenu(MenuItem::Haptics, 0);  // the menu works on the injected value
  TEST_ASSERT_TRUE(app->settings().haptics);
  TEST_ASSERT_EQUAL_UINT8(4, app->settings().brightnessStep);
}

void test_menu_encoder_clamps() {
  openMenu(0);
  Effects e = app->onEncoder(-1, 0);
  TEST_ASSERT_EQUAL(MenuItem::Undo, app->menuItem());
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Bump));
  app->onEncoder(10, 0);
  TEST_ASSERT_EQUAL(MenuItem::Close, app->menuItem());
}

void test_menu_new_game_undo_window() {
  tapSeat(0, 0);
  app->onEncoder(-5, 10);
  app->flush(20);
  TEST_ASSERT_EQUAL_INT16(35, app->game().p[0].life);
  const uint32_t t = 1000;
  Effects e = chooseMenu(MenuItem::NewGame, t);
  TEST_ASSERT_TRUE(e.saveNow);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  for (uint8_t i = 0; i < 4; i++) TEST_ASSERT_EQUAL_INT16(40, app->game().p[i].life);
  TEST_ASSERT_TRUE(app->newGameUndoVisible(t + 9999));
  TEST_ASSERT_FALSE(app->newGameUndoVisible(t + 10000));
  tapCenter(t + 9999);
  TEST_ASSERT_EQUAL_INT16(35, app->game().p[0].life);
  TEST_ASSERT_FALSE(app->newGameUndoVisible(t + 9999));

  // New game again; after the window closes, a center tap does nothing.
  const uint32_t t2 = 20000;
  chooseMenu(MenuItem::NewGame, t2);
  TEST_ASSERT_EQUAL_INT16(40, app->game().p[0].life);
  e = tapCenter(t2 + 10000);
  TEST_ASSERT_EQUAL_INT16(40, app->game().p[0].life);
  TEST_ASSERT_EQUAL_UINT8(0, e.hapticCount);
}

void test_new_game_undo_window_closes_on_commit() {
  chooseMenu(MenuItem::NewGame, 100);
  tapSeat(0, 200);
  app->onEncoder(-1, 300);
  app->onTimer(2300);
  TEST_ASSERT_EQUAL_INT16(39, app->game().p[0].life);
  TEST_ASSERT_FALSE(app->newGameUndoVisible(2400));
  tapCenter(2400);
  TEST_ASSERT_EQUAL_INT16(39, app->game().p[0].life);
}

void test_new_game_undo_drops_uncommitted_change() {
  tapSeat(0, 0);
  app->onEncoder(-4, 10);
  app->flush(20);
  chooseMenu(MenuItem::NewGame, 100);
  tapSeat(2, 200);
  app->onEncoder(-1, 300);  // pending only, not committed
  TEST_ASSERT_TRUE(app->newGameUndoVisible(400));
  tapCenter(400);
  TEST_ASSERT_EQUAL_INT16(36, app->game().p[0].life);
  TEST_ASSERT_EQUAL_INT16(40, app->game().p[2].life);
  TEST_ASSERT_EQUAL_INT16(0, app->pending().value());
  TEST_ASSERT_FALSE(app->newGameUndoVisible(400));
}

void test_menu_brightness_live() {
  openMenu(0);
  app->onEncoder(static_cast<int16_t>(MenuItem::Brightness), 0);
  Effects e = app->onTap(0, 0, 10);
  TEST_ASSERT_TRUE(app->adjustingBrightness());
  TEST_ASSERT_FALSE(e.saveNow);
  e = app->onEncoder(1, 20);
  TEST_ASSERT_EQUAL_UINT8(3, app->settings().brightnessStep);
  TEST_ASSERT_TRUE(e.redraw);
  TEST_ASSERT_FALSE(e.saveNow);
  app->onEncoder(5, 30);
  TEST_ASSERT_EQUAL_UINT8(4, app->settings().brightnessStep);
  e = app->onTap(0, 0, 40);
  TEST_ASSERT_TRUE(e.saveNow);
  TEST_ASSERT_FALSE(app->adjustingBrightness());
  TEST_ASSERT_EQUAL(Screen::Menu, app->screen());
  TEST_ASSERT_EQUAL_UINT8(4, app->toSaved().settings.brightnessStep);
}

void test_menu_haptics_toggle() {
  TEST_ASSERT_TRUE(app->settings().haptics);
  Effects e = chooseMenu(MenuItem::Haptics, 0);
  TEST_ASSERT_FALSE(app->settings().haptics);
  TEST_ASSERT_TRUE(e.saveNow);
  TEST_ASSERT_EQUAL(Screen::Menu, app->screen());
  e = app->onTap(0, 0, 10);
  TEST_ASSERT_TRUE(app->settings().haptics);
}

void test_menu_timeout_10s() {
  const uint32_t t = 500;
  openMenu(t);
  app->onTimer(t + 9999);
  TEST_ASSERT_EQUAL(Screen::Menu, app->screen());
  Effects e = app->onTimer(t + 10000);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_TRUE(e.redraw);
}

void test_menu_timeout_saves_brightness() {
  openMenu(0);
  app->onEncoder(static_cast<int16_t>(MenuItem::Brightness), 0);
  app->onTap(0, 0, 0);
  app->onEncoder(-1, 1000);
  Effects e = app->onTimer(10999);
  TEST_ASSERT_EQUAL(Screen::Menu, app->screen());
  e = app->onTimer(11000);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_TRUE(e.saveNow);
  TEST_ASSERT_FALSE(app->adjustingBrightness());
  TEST_ASSERT_EQUAL_UINT8(1, app->settings().brightnessStep);
}

void test_new_setup_fewer_players_clears_selection() {
  tapSeat(3, 0);
  TEST_ASSERT_EQUAL_INT8(3, app->selectedSeat());
  chooseMenu(MenuItem::NewSetup, 10);
  TEST_ASSERT_EQUAL(Screen::Setup, app->screen());
  TEST_ASSERT_EQUAL(SetupStep::SameAsLast, app->setupStep());
  app->onEncoder(1, 20);
  app->onTap(0, 0, 30);  // Change
  app->onTap(0, 0, 40);  // Format: Commander
  TEST_ASSERT_EQUAL(SetupStep::Players, app->setupStep());
  app->onEncoder(-2, 50);
  TEST_ASSERT_EQUAL_UINT8(2, app->draftConfig().players);
  Effects e = app->onTap(0, 0, 60);
  TEST_ASSERT_TRUE(e.saveNow);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_EQUAL_UINT8(2, app->game().config.players);
  TEST_ASSERT_EQUAL_INT8(-1, app->selectedSeat());
  e = app->onEncoder(-3, 70);
  TEST_ASSERT_EQUAL_INT16(0, app->pending().value());
  TEST_ASSERT_EQUAL_UINT8(0, e.hapticCount);
  app->onTap(180, 20, 80);  // seat 1 of 2 (top)
  TEST_ASSERT_EQUAL_INT8(1, app->selectedSeat());
  app->onLongPress(180, 20, 90);
  TEST_ASSERT_EQUAL(Screen::Detail, app->screen());
  TEST_ASSERT_EQUAL_UINT8(2, app->detailCounterCount());
  TEST_ASSERT_EQUAL_UINT8(0, app->detailTarget(1).source);
  TEST_ASSERT_EQUAL_UINT8(1, app->detailTarget(1).player);
}

void test_undo_new_game_restores_valid_selection() {
  // 2-player game, then New setup to 4 players, select seat 3, menu Undo pops the old 2p game.
  app->startGameForTest(makeConfig(Format::Standard, 2), 0);
  chooseMenu(MenuItem::NewSetup, 10);
  app->onEncoder(1, 20);
  app->onTap(0, 0, 30);
  app->onTap(0, 0, 40);
  app->onEncoder(2, 50);
  app->onTap(0, 0, 60);
  TEST_ASSERT_EQUAL_UINT8(4, app->game().config.players);
  tapSeat(3, 70);
  chooseMenu(MenuItem::Undo, 80);
  TEST_ASSERT_EQUAL_UINT8(2, app->game().config.players);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_EQUAL_INT8(-1, app->selectedSeat());
  TEST_ASSERT_FALSE(app->pending().hasTarget());
  TEST_ASSERT_FALSE(app->newGameUndoVisible(90));
}

void test_boot_setup_menu_long_press_acts_as_tap_hold_ignored() {
  // Boot: centre-hold and hold-tick are no-ops
  App a(savedWithGame(), 0);
  Effects e = a.onCenterHold(0);
  TEST_ASSERT_EQUAL(Screen::Boot, a.screen());
  TEST_ASSERT_EQUAL_UINT8(0, e.hapticCount);
  e = a.onHoldTick(0);
  TEST_ASSERT_EQUAL_UINT8(0, e.hapticCount);
  // Boot: a slow tap confirms "Continue"
  e = a.onLongPress(180, 340, 10);
  TEST_ASSERT_EQUAL(Screen::Table, a.screen());
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Select));

  // Setup: a slow tap confirms "Same as last"
  App b(defaultSaved(), 0);
  e = b.onCenterHold(0);
  TEST_ASSERT_EQUAL(Screen::Setup, b.screen());
  TEST_ASSERT_EQUAL_UINT8(0, b.onHoldTick(0).hapticCount);
  e = b.onLongPress(180, 340, 10);
  TEST_ASSERT_EQUAL(Screen::Table, b.screen());
  TEST_ASSERT_TRUE(e.saveNow);

  // Menu: centre-hold is a no-op, a slow tap confirms the item
  openMenu(0);
  e = app->onCenterHold(10);
  TEST_ASSERT_EQUAL(Screen::Menu, app->screen());
  TEST_ASSERT_EQUAL_UINT8(0, e.hapticCount);
  TEST_ASSERT_EQUAL_UINT8(0, app->onHoldTick(10).hapticCount);
  app->onEncoder(static_cast<int16_t>(MenuItem::Close), 20);
  e = app->onLongPress(180, 340, 30);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_TRUE(hasHaptic(e, HapticEvent::Select));
}

void test_setup_format_change_normalizes_draft() {
  App a(defaultSaved(), 0);  // lastConfig Commander 4p
  TEST_ASSERT_EQUAL(Format::Commander, a.toSaved().lastConfig.format);
  a.onEncoder(1, 10);
  a.onTap(0, 0, 20);  // Change
  a.onEncoder(-1, 30);
  TEST_ASSERT_EQUAL(Format::Standard, a.draftConfig().format);
  TEST_ASSERT_EQUAL_UINT8(20, a.draftConfig().startLife);
  TEST_ASSERT_EQUAL_UINT8(4, a.draftConfig().players);
  a.onEncoder(1, 40);
  TEST_ASSERT_EQUAL(Format::Commander, a.draftConfig().format);
  TEST_ASSERT_EQUAL_UINT8(40, a.draftConfig().startLife);
}

static void newSetupPlayers(int16_t playerDelta, uint32_t t) {
  chooseMenu(MenuItem::NewSetup, t);
  app->onEncoder(1, t);
  app->onTap(0, 0, t);  // Change
  app->onTap(0, 0, t);  // Format unchanged -> Players
  app->onEncoder(playerDelta, t);
  app->onTap(0, 0, t);  // start
}

void test_center_undo_of_new_game_restores_last_config() {
  newSetupPlayers(-2, 100);  // 4p -> 2p
  TEST_ASSERT_EQUAL_UINT8(2, app->toSaved().lastConfig.players);
  tapCenter(200);
  TEST_ASSERT_EQUAL_UINT8(4, app->game().config.players);
  TEST_ASSERT_EQUAL_UINT8(4, app->toSaved().lastConfig.players);
  TEST_ASSERT_EQUAL(Format::Commander, app->toSaved().lastConfig.format);
}

void test_menu_undo_of_new_game_restores_last_config() {
  newSetupPlayers(-1, 100);  // 4p -> 3p
  TEST_ASSERT_EQUAL_UINT8(3, app->toSaved().lastConfig.players);
  chooseMenu(MenuItem::Undo, 200);
  TEST_ASSERT_EQUAL_UINT8(4, app->game().config.players);
  TEST_ASSERT_EQUAL_UINT8(4, app->toSaved().lastConfig.players);
}

void test_undo_after_commit_keeps_last_config() {
  newSetupPlayers(-2, 100);  // 4p -> 2p
  tapSeat(0, 200);           // 2p: seat 0 still bottom
  app->onEncoder(-1, 210);
  app->flush(220);
  chooseMenu(MenuItem::Undo, 300);  // pops the change, not the new game
  TEST_ASSERT_EQUAL_UINT8(2, app->game().config.players);
  TEST_ASSERT_EQUAL_UINT8(2, app->toSaved().lastConfig.players);
}

void test_new_game_window_closed_by_timer() {
  const uint32_t start = 1000;
  chooseMenu(MenuItem::NewGame, start);
  TEST_ASSERT_TRUE(app->newGameUndoVisible(start + 5));
  app->onTimer(start + kNewGameUndoMs);
  TEST_ASSERT_FALSE(app->newGameUndoVisible(start + 5));
  TEST_ASSERT_FALSE(app->newGameUndoVisible(start));
}

void test_detail_timeout_after_undo_drops_selection() {
  // 2p game, New setup to 4p, open Detail on seat 3, undo pops the 2p game.
  app->startGameForTest(makeConfig(Format::Standard, 2), 0);
  newSetupPlayers(2, 10);
  TEST_ASSERT_EQUAL_UINT8(4, app->game().config.players);
  app->onLongPress(kSeatX[3], kSeatY[3], 100);
  TEST_ASSERT_EQUAL(Screen::Detail, app->screen());
  app->undo(200);
  TEST_ASSERT_EQUAL_UINT8(2, app->game().config.players);
  TEST_ASSERT_EQUAL_INT8(-1, app->selectedSeat());
  app->onTimer(200 + kDetailTimeoutMs);
  TEST_ASSERT_EQUAL(Screen::Table, app->screen());
  TEST_ASSERT_FALSE(app->pending().hasTarget());
}

void test_detail_ring_offset_nonzero_seat() {
  app->onLongPress(180, 20, 0);  // seat 2
  TEST_ASSERT_EQUAL_UINT8(2, app->detailSeat());
  app->onTap(340, 180, 10);  // seat 3's position
  TEST_ASSERT_EQUAL_UINT8(1, app->detailCounter());
  TEST_ASSERT_EQUAL(CounterKind::Commander, app->pending().target().kind);
  TEST_ASSERT_EQUAL_UINT8(3, app->pending().target().source);
}

void test_to_saved_roundtrip() {
  tapSeat(1, 0);
  app->onEncoder(-7, 10);
  app->flush(20);
  chooseMenu(MenuItem::Haptics, 30);
  SavedData s = app->toSaved();
  uint8_t buf[kEncodedMax];
  size_t n = encode(s, buf, sizeof buf);
  TEST_ASSERT_EQUAL(kEncodedSize, n);
  SavedData d = defaultSaved();
  TEST_ASSERT_TRUE(decode(buf, n, d));
  TEST_ASSERT_TRUE(d.hasGame);
  for (uint8_t i = 0; i < 4; i++) TEST_ASSERT_EQUAL_INT16(app->game().p[i].life, d.game.p[i].life);
  TEST_ASSERT_EQUAL_INT16(33, d.game.p[1].life);
  TEST_ASSERT_FALSE(d.settings.haptics);
  TEST_ASSERT_EQUAL_UINT8(app->settings().brightnessStep, d.settings.brightnessStep);
  TEST_ASSERT_EQUAL(Format::Commander, d.lastConfig.format);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_boot_when_saved_game);
  RUN_TEST(test_boot_new_game_goes_to_setup);
  RUN_TEST(test_setup_when_no_game);
  RUN_TEST(test_setup_same_as_last_one_tap);
  RUN_TEST(test_setup_custom_flow);
  RUN_TEST(test_setup_selection_clamps);
  RUN_TEST(test_center_hold_opens_menu_and_commits);
  RUN_TEST(test_hold_tick_in_table);
  RUN_TEST(test_menu_undo_returns_to_table);
  RUN_TEST(test_menu_close_returns_to_table);
  RUN_TEST(test_menu_home_goes_home_and_commits_pending);
  RUN_TEST(test_set_settings_applies);
  RUN_TEST(test_menu_encoder_clamps);
  RUN_TEST(test_menu_new_game_undo_window);
  RUN_TEST(test_new_game_undo_window_closes_on_commit);
  RUN_TEST(test_new_game_undo_drops_uncommitted_change);
  RUN_TEST(test_menu_brightness_live);
  RUN_TEST(test_menu_haptics_toggle);
  RUN_TEST(test_menu_timeout_10s);
  RUN_TEST(test_menu_timeout_saves_brightness);
  RUN_TEST(test_new_setup_fewer_players_clears_selection);
  RUN_TEST(test_undo_new_game_restores_valid_selection);
  RUN_TEST(test_boot_setup_menu_long_press_acts_as_tap_hold_ignored);
  RUN_TEST(test_setup_format_change_normalizes_draft);
  RUN_TEST(test_center_undo_of_new_game_restores_last_config);
  RUN_TEST(test_menu_undo_of_new_game_restores_last_config);
  RUN_TEST(test_undo_after_commit_keeps_last_config);
  RUN_TEST(test_new_game_window_closed_by_timer);
  RUN_TEST(test_detail_timeout_after_undo_drops_selection);
  RUN_TEST(test_detail_ring_offset_nonzero_seat);
  RUN_TEST(test_to_saved_roundtrip);
  int r = UNITY_END();
  delete app;
  return r;
}
