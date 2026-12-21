#include "app.h"

#include "geometry.h"

namespace mtg {

void Effects::haptic(HapticEvent e) {
  if (hapticCount >= 4) return;
  if (e == HapticEvent::Tick) {
    for (uint8_t i = 0; i < hapticCount; i++)
      if (haptics[i] == HapticEvent::Tick) return;
  }
  haptics[hapticCount++] = e;
}

App::App(const SavedData& loaded, uint32_t /*nowMs*/)
    : settings_(loaded.settings),
      lastConfig_(loaded.lastConfig),
      hasGame_(loaded.hasGame),
      game_(loaded.game),
      screen_(loaded.hasGame ? Screen::Boot : Screen::Setup) {}

void App::startGameForTest(const GameConfig& c, uint32_t /*nowMs*/) {
  game_ = newGame(c);
  lastConfig_ = c;
  hasGame_ = true;
  screen_ = Screen::Table;
  selectedSeat_ = -1;
  pending_.clearTarget();
  history_.clear();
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
    fx.saveDirty = true;
    fx.redraw = true;
  }
  if (r.lifeAlsoChanged) fx.haptic(HapticEvent::Double);
  if (r.becameLethal) fx.haptic(HapticEvent::Lethal);
}

void App::enterTable(Effects& fx) {
  commit(fx);
  screen_ = Screen::Table;
  pending_.setTarget(Target{CounterKind::Life, static_cast<uint8_t>(selectedSeat_), 0});
  fx.redraw = true;
}

Effects App::tableTap(int16_t x, int16_t y) {
  Effects fx;
  const int8_t seat = hitTest(x, y, game_.config.players);
  if (seat == kHitCenter) return fx;  // undo-new-game window: Task 10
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

Effects App::onTap(int16_t x, int16_t y, uint32_t nowMs) {
  switch (screen_) {
    case Screen::Table: return tableTap(x, y);
    case Screen::Detail: lastInputMs_ = nowMs; return detailTap(x, y);
    default: return Effects{};  // Boot/Setup/Menu: Task 10
  }
}

Effects App::onLongPress(int16_t x, int16_t y, uint32_t nowMs) {
  Effects fx;
  switch (screen_) {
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
    default: return fx;  // Boot/Setup/Menu: Task 10
  }
}

Effects App::onHoldTick(uint32_t /*nowMs*/) { return Effects{}; }    // Task 10
Effects App::onCenterHold(uint32_t /*nowMs*/) { return Effects{}; }  // Task 10

Effects App::onEncoder(int16_t detents, uint32_t nowMs) {
  switch (screen_) {
    case Screen::Table:
      if (selectedSeat_ < 0) return Effects{};
      return adjustPending(detents, nowMs);
    case Screen::Detail: lastInputMs_ = nowMs; return adjustPending(detents, nowMs);
    default: return Effects{};  // Boot/Setup/Menu: Task 10
  }
}

Effects App::onTimer(uint32_t nowMs) {
  Effects fx;
  if (pending_.due(nowMs)) commit(fx);
  if (screen_ == Screen::Detail && static_cast<uint32_t>(nowMs - lastInputMs_) >= kDetailTimeoutMs)
    enterTable(fx);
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
    fx.haptic(HapticEvent::Bump);
    fx.redraw = true;
    fx.saveDirty = true;
  }
  return fx;
}

}  // namespace mtg
