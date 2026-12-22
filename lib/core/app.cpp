#include "app.h"

#include "geometry.h"

namespace mtg {

namespace {

uint8_t hapticPriority(HapticEvent e) {
  switch (e) {
    case HapticEvent::Lethal: return 6;
    case HapticEvent::Double: return 5;
    case HapticEvent::Warn: return 4;
    case HapticEvent::Confirm: return 3;
    case HapticEvent::Select: return 2;
    case HapticEvent::Bump: return 1;
    case HapticEvent::Tick: return 0;
  }
  return 0;
}

void merge(Effects& into, const Effects& from) {
  for (uint8_t i = 0; i < from.hapticCount; i++) into.haptic(from.haptics[i]);
  into.redraw = into.redraw || from.redraw;
  into.saveDirty = into.saveDirty || from.saveDirty;
  into.saveNow = into.saveNow || from.saveNow;
  into.goHome = into.goHome || from.goHome;
}

// Moves value by detents within [lo, hi] without wrap: Tick + redraw if it changed, Bump if blocked.
int32_t stepClamped(int32_t value, int16_t detents, int32_t lo, int32_t hi, Effects& fx) {
  int32_t next = value + detents;
  if (next < lo || next > hi) {
    fx.haptic(HapticEvent::Bump);
    next = next < lo ? lo : hi;
  }
  if (next != value) {
    fx.haptic(HapticEvent::Tick);
    fx.redraw = true;
  }
  return next;
}

}  // namespace

void Effects::haptic(HapticEvent e) {
  constexpr uint8_t kCap = sizeof(haptics) / sizeof(haptics[0]);
  for (uint8_t i = 0; i < hapticCount; i++)
    if (haptics[i] == e) return;
  const uint8_t prio = hapticPriority(e);
  uint8_t pos = 0;
  while (pos < hapticCount && hapticPriority(haptics[pos]) >= prio) pos++;
  if (pos >= kCap) return;  // full and lower than everything kept
  uint8_t last = hapticCount < kCap ? hapticCount : static_cast<uint8_t>(kCap - 1);
  for (uint8_t i = last; i > pos; i--) haptics[i] = haptics[i - 1];
  haptics[pos] = e;
  if (hapticCount < kCap) hapticCount++;
}

App::App(const SavedData& loaded, uint32_t /*nowMs*/)
    : settings_(loaded.settings),
      lastConfig_(loaded.lastConfig),
      hasGame_(loaded.hasGame),
      game_(loaded.game),
      screen_(loaded.hasGame ? Screen::Boot : Screen::Setup),
      draft_(loaded.lastConfig) {}

void App::startGameForTest(const GameConfig& c, uint32_t /*nowMs*/) {
  game_ = newGame(c);
  lastConfig_ = c;
  hasGame_ = true;
  screen_ = Screen::Table;
  selectedSeat_ = -1;
  pending_.clearTarget();
  history_.clear();
  newGameUndoOpen_ = false;
  popRestoresLastConfig_ = false;
}

SavedData App::toSaved() const { return SavedData{settings_, lastConfig_, hasGame_, game_}; }

uint8_t App::detailCounterCount() const {
  return static_cast<uint8_t>(1 + (commanderEnabled(game_.config) ? game_.config.players - 1 : 0));
}

Target App::detailTarget(uint8_t counterIdx) const {
  if (counterIdx == 0) return Target{CounterKind::Poison, detailSeat_, 0};
  return Target{CounterKind::Commander, detailSeat_,
                static_cast<uint8_t>((detailSeat_ + counterIdx) % game_.config.players)};
}

void App::commit(Effects& fx) {
  if (pending_.value() == 0) return;
  const Target t = pending_.target();
  const int16_t delta = pending_.take();
  const GameState snapshot = game_;
  const ApplyResult r = apply(game_, t, delta);
  if (r.applied != 0 || r.lifeAlsoChanged) {
    history_.push(snapshot);
    newGameUndoOpen_ = false;  // center-Undo may only restore the previous game
    popRestoresLastConfig_ = false;
    fx.saveDirty = true;
    fx.redraw = true;
  }
  if (r.lifeAlsoChanged) fx.haptic(HapticEvent::Double);
  if (r.becameLethal) fx.haptic(HapticEvent::Lethal);
}

void App::enterTable(Effects& fx) {
  commit(fx);
  screen_ = Screen::Table;
  if (selectedSeat_ >= 0)
    pending_.setTarget(Target{CounterKind::Life, static_cast<uint8_t>(selectedSeat_), 0});
  else
    pending_.clearTarget();
  fx.redraw = true;
}

Effects App::tableTap(int16_t x, int16_t y, uint32_t nowMs) {
  Effects fx;
  const int8_t seat = hitTest(x, y, game_.config.players);
  if (seat == kHitCenter) {
    if (!newGameUndoVisible(nowMs)) return fx;
    pending_.take();  // an uncommitted change in the new game is dropped with it
    fx = undo(nowMs);
    newGameUndoOpen_ = false;
    return fx;
  }
  if (seat != selectedSeat_) {
    commit(fx);
    selectedSeat_ = seat;
    pending_.setTarget(Target{CounterKind::Life, static_cast<uint8_t>(seat), 0});
  }
  fx.haptic(HapticEvent::Select);
  fx.redraw = true;
  return fx;
}

Effects App::detailTap(int16_t x, int16_t y) {
  Effects fx;
  const int8_t idx =
      ringHitTest(x, y, detailCounterCount(), seatAngleDeg(detailSeat_, game_.config.players));
  if (idx == kHitCenter) {
    enterTable(fx);
    return fx;
  }
  commit(fx);
  detailCounter_ = static_cast<uint8_t>(idx);
  pending_.setTarget(detailTarget(detailCounter_));
  fx.haptic(HapticEvent::Select);
  fx.redraw = true;
  return fx;
}

Effects App::adjustPending(int16_t detents, uint32_t nowMs) {
  Effects fx;
  if (detents == 0 || !pending_.hasTarget()) return fx;
  const Target t = pending_.target();
  const int16_t dir = detents > 0 ? 1 : -1;
  const int32_t units = detents > 0 ? int32_t(detents) : -int32_t(detents);
  const int32_t base = counterValue(game_, t);
  int32_t accepted = 0;
  for (int32_t i = 0; i < units; i++) {
    const int32_t candidate = pending_.value() + accepted + dir;
    const int32_t v = base + candidate;
    if (v < counterMin(t) || v > counterMax(t)) {
      fx.haptic(HapticEvent::Bump);
      break;
    }
    accepted += dir;
  }
  if (accepted != 0) {
    pending_.add(static_cast<int16_t>(accepted), nowMs);
    fx.haptic(HapticEvent::Tick);
    fx.redraw = true;
  }
  return fx;
}

bool App::newGameUndoVisible(uint32_t nowMs) const {
  return newGameUndoOpen_ && static_cast<uint32_t>(nowMs - newGameUndoStartMs_) < kNewGameUndoMs;
}

void App::startGame(const GameConfig& cfg, uint32_t nowMs, Effects& fx) {
  if (hasGame_) {
    history_.push(game_);
    newGameUndoOpen_ = true;
    newGameUndoStartMs_ = nowMs;
    popRestoresLastConfig_ = true;
    prevLastConfig_ = lastConfig_;
  }
  game_ = newGame(cfg);
  lastConfig_ = cfg;
  hasGame_ = true;
  selectedSeat_ = -1;
  pending_.clearTarget();
  screen_ = Screen::Table;
  fx.saveNow = true;
  fx.redraw = true;
}

void App::enterSetup(Effects& fx) {
  screen_ = Screen::Setup;
  setupStep_ = SetupStep::SameAsLast;
  setupSame_ = true;
  draft_ = lastConfig_;
  fx.redraw = true;
}

void App::leaveMenu(Effects& fx) {
  adjustingBrightness_ = false;
  screen_ = Screen::Table;
  dropInvalidSelection();
  if (selectedSeat_ >= 0)
    pending_.setTarget(Target{CounterKind::Life, static_cast<uint8_t>(selectedSeat_), 0});
  else
    pending_.clearTarget();
  fx.redraw = true;
}

// After an undo the restored game may have fewer players than the selected seat.
void App::dropInvalidSelection() {
  if (selectedSeat_ >= static_cast<int8_t>(game_.config.players)) {
    selectedSeat_ = -1;
    pending_.clearTarget();
  }
}

Effects App::bootTap() {
  Effects fx;
  fx.haptic(HapticEvent::Select);
  if (bootContinue_) {
    screen_ = Screen::Table;
    selectedSeat_ = -1;
    pending_.clearTarget();
    fx.redraw = true;
  } else {
    enterSetup(fx);
  }
  return fx;
}

Effects App::setupTap(uint32_t nowMs) {
  Effects fx;
  fx.haptic(HapticEvent::Select);
  fx.redraw = true;
  switch (setupStep_) {
    case SetupStep::SameAsLast:
      if (setupSame_) {
        startGame(lastConfig_, nowMs, fx);
      } else {
        draft_.format = lastConfig_.format;
        setupStep_ = SetupStep::Format;
      }
      break;
    case SetupStep::Format:
      if (draft_.format == Format::Custom) {
        draft_.startLife = lastConfig_.format == Format::Custom ? lastConfig_.startLife : 20;
        setupStep_ = SetupStep::CustomLife;
      } else {
        setupStep_ = SetupStep::Players;
      }
      break;
    case SetupStep::CustomLife: setupStep_ = SetupStep::Players; break;
    case SetupStep::Players:
      startGame(makeConfig(draft_.format, draft_.players, draft_.startLife), nowMs, fx);
      break;
  }
  return fx;
}

Effects App::menuTap(uint32_t nowMs) {
  Effects fx;
  menuLastInputMs_ = nowMs;
  fx.haptic(HapticEvent::Select);
  fx.redraw = true;
  if (adjustingBrightness_) {
    adjustingBrightness_ = false;
    fx.saveNow = true;
    return fx;
  }
  switch (menuItem_) {
    case MenuItem::Undo:
      merge(fx, undo(nowMs));
      leaveMenu(fx);
      break;
    case MenuItem::NewGame: {
      const GameConfig cfg = game_.config;
      startGame(cfg, nowMs, fx);
      break;
    }
    case MenuItem::NewSetup: enterSetup(fx); break;
    case MenuItem::Brightness: adjustingBrightness_ = true; break;
    case MenuItem::Haptics:
      settings_.haptics = !settings_.haptics;
      fx.saveNow = true;
      break;
    case MenuItem::Home:
      merge(fx, flush(nowMs));  // nothing may be left unsaved when the app is left
      leaveMenu(fx);
      fx.goHome = true;
      break;
    case MenuItem::Close: leaveMenu(fx); break;
  }
  return fx;
}

Effects App::setupEncoder(int16_t detents) {
  Effects fx;
  switch (setupStep_) {
    case SetupStep::SameAsLast:
      setupSame_ = stepClamped(setupSame_ ? 0 : 1, detents, 0, 1, fx) == 0;
      break;
    case SetupStep::Format:
      draft_.format = static_cast<Format>(
          stepClamped(static_cast<int32_t>(draft_.format), detents, 0, int32_t(Format::Custom), fx));
      draft_ = makeConfig(draft_.format, draft_.players, draft_.startLife);
      break;
    case SetupStep::CustomLife:
      draft_.startLife = static_cast<uint8_t>(stepClamped(draft_.startLife, detents, 1, 99, fx));
      break;
    case SetupStep::Players:
      draft_.players = static_cast<uint8_t>(stepClamped(draft_.players, detents, 2, kMaxPlayers, fx));
      break;
  }
  return fx;
}

Effects App::menuEncoder(int16_t detents, uint32_t nowMs) {
  Effects fx;
  menuLastInputMs_ = nowMs;
  if (adjustingBrightness_) {
    settings_.brightnessStep =
        static_cast<uint8_t>(stepClamped(settings_.brightnessStep, detents, 0, kBrightnessSteps - 1, fx));
  } else {
    menuItem_ = static_cast<MenuItem>(
        stepClamped(static_cast<int32_t>(menuItem_), detents, 0, int32_t(MenuItem::Close), fx));
  }
  return fx;
}

Effects App::onTap(int16_t x, int16_t y, uint32_t nowMs) {
  switch (screen_) {
    case Screen::Boot: return bootTap();
    case Screen::Setup: return setupTap(nowMs);
    case Screen::Table: return tableTap(x, y, nowMs);
    case Screen::Detail: lastInputMs_ = nowMs; return detailTap(x, y);
    case Screen::Menu: return menuTap(nowMs);
  }
  return Effects{};
}

Effects App::onLongPress(int16_t x, int16_t y, uint32_t nowMs) {
  Effects fx;
  switch (screen_) {
    case Screen::Boot:
    case Screen::Setup:
    case Screen::Menu: return onTap(x, y, nowMs);  // a slow tap still confirms
    case Screen::Table: {
      const int8_t seat = hitTest(x, y, game_.config.players);
      if (seat == kHitCenter) return fx;
      commit(fx);
      selectedSeat_ = seat;
      screen_ = Screen::Detail;
      detailSeat_ = static_cast<uint8_t>(seat);
      detailCounter_ = 0;
      pending_.setTarget(detailTarget(0));
      lastInputMs_ = nowMs;
      fx.haptic(HapticEvent::Select);
      fx.redraw = true;
      return fx;
    }
    case Screen::Detail: lastInputMs_ = nowMs; return fx;
  }
  return fx;
}

Effects App::onHoldTick(uint32_t /*nowMs*/) {
  Effects fx;
  if (screen_ != Screen::Table && screen_ != Screen::Detail) return fx;
  fx.haptic(HapticEvent::Tick);
  fx.redraw = true;
  return fx;
}

Effects App::onCenterHold(uint32_t nowMs) {
  Effects fx;
  if (screen_ != Screen::Table && screen_ != Screen::Detail) return fx;
  commit(fx);
  screen_ = Screen::Menu;
  menuItem_ = MenuItem::Undo;
  adjustingBrightness_ = false;
  menuLastInputMs_ = nowMs;
  fx.haptic(HapticEvent::Confirm);
  fx.redraw = true;
  return fx;
}

Effects App::onEncoder(int16_t detents, uint32_t nowMs) {
  switch (screen_) {
    case Screen::Table:
      if (selectedSeat_ < 0) return Effects{};
      return adjustPending(detents, nowMs);
    case Screen::Detail: lastInputMs_ = nowMs; return adjustPending(detents, nowMs);
    case Screen::Boot: {
      Effects fx;
      bootContinue_ = stepClamped(bootContinue_ ? 0 : 1, detents, 0, 1, fx) == 0;
      return fx;
    }
    case Screen::Setup: return setupEncoder(detents);
    case Screen::Menu: return menuEncoder(detents, nowMs);
  }
  return Effects{};
}

Effects App::onTimer(uint32_t nowMs) {
  Effects fx;
  if (pending_.due(nowMs)) commit(fx);
  if (newGameUndoOpen_ && static_cast<uint32_t>(nowMs - newGameUndoStartMs_) >= kNewGameUndoMs)
    newGameUndoOpen_ = false;
  if (screen_ == Screen::Detail && static_cast<uint32_t>(nowMs - lastInputMs_) >= kDetailTimeoutMs)
    enterTable(fx);
  if (screen_ == Screen::Menu && static_cast<uint32_t>(nowMs - menuLastInputMs_) >= kMenuTimeoutMs) {
    if (adjustingBrightness_) fx.saveNow = true;
    leaveMenu(fx);
  }
  return fx;
}

Effects App::flush(uint32_t /*nowMs*/) {
  Effects fx;
  commit(fx);
  fx.saveNow = true;
  return fx;
}

Effects App::undo(uint32_t /*nowMs*/) {
  Effects fx;
  if (pending_.value() != 0) {
    pending_.take();
    fx.haptic(HapticEvent::Bump);
    fx.redraw = true;
  } else if (history_.pop(game_)) {
    newGameUndoOpen_ = false;
    if (popRestoresLastConfig_) lastConfig_ = prevLastConfig_;
    popRestoresLastConfig_ = false;
    dropInvalidSelection();
    fx.haptic(HapticEvent::Bump);
    fx.redraw = true;
    fx.saveDirty = true;
  }
  return fx;
}

}  // namespace mtg
