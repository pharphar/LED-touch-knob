#include "pomodoro.h"

#include "pomo_persist.h"

namespace mtg {

namespace {

constexpr uint32_t kMsPerMin = 60000;

void haptic(PomoEffects& fx, HapticEvent e) {
  fx.haptic = e;
  fx.hasHaptic = true;
}

// Moves value by d within [lo, hi] without wrap: Bump if blocked, otherwise Tick if it changed.
int32_t stepClamped(int32_t value, int16_t d, int32_t lo, int32_t hi, PomoEffects& fx) {
  int32_t next = value + d;
  if (next < lo || next > hi) {
    haptic(fx, HapticEvent::Bump);
    return next < lo ? lo : hi;
  }
  if (next != value) haptic(fx, HapticEvent::Tick);
  return next;
}

void stepValue(uint8_t& value, int16_t d, uint8_t lo, uint8_t hi, PomoEffects& fx) {
  value = static_cast<uint8_t>(stepClamped(value, d, lo, hi, fx));
}

}  // namespace

PomoConfig defaultPomoConfig() { return PomoConfig{25, 5, 15, 4, true}; }

Pomodoro::Pomodoro(const PomoConfig& c, uint32_t /*nowMs*/) : config_(c) {}

uint8_t Pomodoro::phaseMinutes() const {
  switch (phase_) {
    case Phase::Focus: return config_.focusMin;
    case Phase::Break: return config_.breakMin;
    case Phase::LongBreak: return config_.longMin;
  }
  return config_.focusMin;
}

uint32_t Pomodoro::periodMs() const {
  if (state_ == PomoState::Running || state_ == PomoState::Paused) return lengthMs_;
  return (overrideMin_ != 0 ? overrideMin_ : phaseMinutes()) * kMsPerMin;
}

uint32_t Pomodoro::remainingMs(uint32_t nowMs) const {
  switch (state_) {
    case PomoState::Waiting: return periodMs();
    case PomoState::Running: {
      const int32_t left = static_cast<int32_t>(endMs_ - nowMs);
      return left > 0 ? static_cast<uint32_t>(left) : 0;
    }
    case PomoState::Paused: return pausedMs_;
    case PomoState::Alarm: return 0;
  }
  return 0;
}

uint32_t Pomodoro::overtimeMs(uint32_t nowMs) const {
  return state_ == PomoState::Alarm ? static_cast<uint32_t>(nowMs - endMs_) : 0;
}

// Rounds can be lowered in the menu in the middle of a round.
uint8_t Pomodoro::roundDone() const { return roundDone_ < config_.rounds ? roundDone_ : config_.rounds; }

void Pomodoro::setSys(uint8_t brightnessStep, bool haptics) {
  brightnessStep_ = brightnessStep < kBrightnessSteps ? brightnessStep : kBrightnessSteps - 1;
  haptics_ = haptics;
}

void Pomodoro::start(uint32_t lengthMs, uint32_t nowMs) {
  const uint32_t left = state_ == PomoState::Paused ? pausedMs_ : lengthMs;
  lengthMs_ = lengthMs;
  endMs_ = nowMs + left;
  lastSaveMs_ = nowMs;
  overrideMin_ = 0;
  state_ = PomoState::Running;
}

void Pomodoro::pause(uint32_t nowMs) {
  pausedMs_ = remainingMs(nowMs);
  state_ = PomoState::Paused;
}

// finished = false for a skipped period, which does not count.
void Pomodoro::advance(bool finished) {
  switch (phase_) {
    case Phase::Focus:
      if (finished) {
        completed_++;
        roundDone_++;
      }
      phase_ = roundDone_ >= config_.rounds ? Phase::LongBreak : Phase::Break;
      break;
    case Phase::LongBreak: roundDone_ = 0; phase_ = Phase::Focus; break;
    case Phase::Break: phase_ = Phase::Focus; break;
  }
  overrideMin_ = 0;
}

void Pomodoro::wait() {
  state_ = PomoState::Waiting;
  overrideMin_ = 0;
}

bool Pomodoro::expire(uint32_t nowMs, PomoEffects& fx) {
  if (state_ != PomoState::Running || remainingMs(nowMs) != 0) return false;
  advance(true);
  state_ = PomoState::Alarm;
  silenced_ = false;
  alarmSlot_ = static_cast<uint32_t>(nowMs - endMs_) / kAlarmRepeatMs;
  if (screen_ == PomoScreen::Menu) closeMenu(fx);
  fx.wake = true;
  fx.alarm = config_.alarm;
  fx.saveNow = true;
  return true;
}

// The press that silenced the alarm ends there: its release is no tap, and holding on opens no menu.
bool Pomodoro::silence(PomoEffects& fx) {
  if (state_ != PomoState::Alarm || silenced_) return false;
  silenced_ = true;
  fx.endPress = true;
  return true;
}

// A value still being edited is saved.
void Pomodoro::closeMenu(PomoEffects& fx) {
  if (editing_ && editSavesPomo()) fx.saveNow = true;
  editing_ = false;
  screen_ = PomoScreen::Timer;
}

void Pomodoro::menuTap(PomoEffects& fx) {
  haptic(fx, HapticEvent::Select);
  if (editing_) {
    editing_ = false;
    fx.saveNow = editSavesPomo();
    return;
  }
  switch (menuItem_) {
    case PomoItem::Focus:
    case PomoItem::Break:
    case PomoItem::LongBreak:
    case PomoItem::Rounds:
    case PomoItem::Brightness: editing_ = true; return;
    case PomoItem::Alarm:
      config_.alarm = !config_.alarm;
      fx.saveNow = true;
      return;
    case PomoItem::Haptics: haptics_ = !haptics_; return;  // the host saves sys
    case PomoItem::ResetCount:
      completed_ = 0;
      fx.saveNow = true;
      return;
    case PomoItem::Skip:
      advance(false);
      wait();
      fx.saveNow = true;
      break;
    case PomoItem::Stop:
      wait();
      fx.saveNow = true;
      break;
    case PomoItem::Home: fx.goHome = true; break;
    case PomoItem::Close: break;
  }
  closeMenu(fx);
}

PomoEffects Pomodoro::onTap(uint32_t nowMs) {
  PomoEffects fx;
  // A period that ran out before onTimer saw it: the tap must not pause it, and the alarm is not yet seen.
  if (expire(nowMs, fx) || silence(fx)) return fx;
  if (screen_ == PomoScreen::Menu) {
    menuLastInputMs_ = nowMs;
    menuTap(fx);
    return fx;
  }
  haptic(fx, HapticEvent::Select);
  if (state_ == PomoState::Running) {
    pause(nowMs);
    fx.saveNow = true;
  } else {
    start(periodMs(), nowMs);
    fx.saveDirty = true;
  }
  return fx;
}

PomoEffects Pomodoro::onEncoder(int16_t d, uint32_t nowMs) {
  PomoEffects fx;
  if (d == 0 || expire(nowMs, fx) || silence(fx)) return fx;
  if (screen_ == PomoScreen::Timer) {
    // Waiting, or Alarm once silenced: sets the one-off length of the next period.
    if (state_ != PomoState::Waiting && state_ != PomoState::Alarm) return fx;
    const uint8_t current = static_cast<uint8_t>(periodMs() / kMsPerMin);
    uint8_t next = current;
    stepValue(next, d, kPomoMinMinutes, kPomoMaxMinutes, fx);
    if (next != current) overrideMin_ = next;
    return fx;
  }
  menuLastInputMs_ = nowMs;
  if (!editing_) {
    menuItem_ = static_cast<PomoItem>(
        stepClamped(static_cast<int32_t>(menuItem_), d, 0, int32_t(PomoItem::Close), fx));
    return fx;
  }
  switch (menuItem_) {
    case PomoItem::Focus: stepValue(config_.focusMin, d, kPomoMinMinutes, kPomoMaxMinutes, fx); break;
    case PomoItem::Break: stepValue(config_.breakMin, d, kPomoMinMinutes, kPomoMaxMinutes, fx); break;
    case PomoItem::LongBreak: stepValue(config_.longMin, d, kPomoMinMinutes, kPomoMaxMinutes, fx); break;
    case PomoItem::Rounds: stepValue(config_.rounds, d, kPomoMinRounds, kPomoMaxRounds, fx); break;
    case PomoItem::Brightness: stepValue(brightnessStep_, d, 0, kBrightnessSteps - 1, fx); break;
    default: break;  // the other items are never edited
  }
  return fx;
}

PomoEffects Pomodoro::onCenterHold(uint32_t nowMs) {
  PomoEffects fx;
  if (expire(nowMs, fx) || silence(fx) || screen_ == PomoScreen::Menu) return fx;
  screen_ = PomoScreen::Menu;
  menuItem_ = PomoItem::Skip;
  editing_ = false;
  menuLastInputMs_ = nowMs;
  haptic(fx, HapticEvent::Confirm);
  return fx;
}

PomoEffects Pomodoro::onHoldTick(uint32_t nowMs) {
  PomoEffects fx;
  if (expire(nowMs, fx) || silence(fx) || screen_ == PomoScreen::Menu) return fx;
  haptic(fx, HapticEvent::Tick);
  return fx;
}

PomoEffects Pomodoro::onLongPress(uint32_t nowMs) {
  PomoEffects fx;
  if (!expire(nowMs, fx)) silence(fx);
  return fx;
}

PomoEffects Pomodoro::onTimer(uint32_t nowMs) {
  PomoEffects fx;
  if (expire(nowMs, fx)) return fx;
  if (state_ == PomoState::Alarm && !silenced_) {
    const uint32_t over = overtimeMs(nowMs);
    const uint32_t slot = over / kAlarmRepeatMs;
    if (over < kAlarmMaxMs && slot > alarmSlot_) {
      alarmSlot_ = slot;
      fx.wake = true;  // the screen stays on while the alarm rings, also with the vibration off
      fx.alarm = config_.alarm;
    }
  }
  if (screen_ == PomoScreen::Menu && static_cast<uint32_t>(nowMs - menuLastInputMs_) >= kPomoMenuTimeoutMs)
    closeMenu(fx);
  if (state_ == PomoState::Running && static_cast<uint32_t>(nowMs - lastSaveMs_) >= kPomoSaveIntervalMs) {
    lastSaveMs_ = nowMs;
    fx.saveDirty = true;
  }
  return fx;
}

PomoEffects Pomodoro::leave(uint32_t nowMs) {
  PomoEffects fx;
  expire(nowMs, fx);
  if (state_ == PomoState::Running) {
    pause(nowMs);
    fx.saveNow = true;
  }
  closeMenu(fx);
  fx.wake = false;
  fx.alarm = false;
  return fx;
}

PomoSaved Pomodoro::toSaved(uint32_t nowMs) const {
  Pomodoro p = *this;
  PomoEffects ignored;
  p.expire(nowMs, ignored);  // the period may have run out before onTimer saw it
  PomoSaved s{p.config_, p.phase_, PomoState::Waiting, 0, p.roundDone(), p.completed_};
  if (p.state_ == PomoState::Running || p.state_ == PomoState::Paused) {
    s.state = PomoState::Paused;
    s.remainingMs = p.remainingMs(nowMs);
  }
  return s;
}

Pomodoro Pomodoro::fromSaved(const PomoSaved& s, uint32_t nowMs) {
  Pomodoro p(s.config, nowMs);
  p.phase_ = s.phase;
  p.roundDone_ = s.roundDone;
  p.completed_ = s.completed;
  if (s.state == PomoState::Running || s.state == PomoState::Paused) {
    // The period's own length is not saved: the ring uses the configured one, or the time left if that is longer.
    const uint32_t configured = p.periodMs();
    p.lengthMs_ = s.remainingMs > configured ? s.remainingMs : configured;
    p.pausedMs_ = s.remainingMs;
    p.state_ = PomoState::Paused;
  }
  return p;
}

PowerPolicy pomoPolicy(const Pomodoro& p, uint32_t nowMs) {
  switch (p.state()) {
    case PomoState::Waiting: return kDefaultPolicy;
    case PomoState::Running: return PowerPolicy{kPomoRunningDimMs, true, false};
    case PomoState::Paused: return PowerPolicy{kDimAfterMs, true, false};
    case PomoState::Alarm: {
      const bool ringing = !p.alarmSilenced() && p.overtimeMs(nowMs) < kAlarmMaxMs;
      return ringing ? PowerPolicy{kDimAfterMs, false, false} : kDefaultPolicy;
    }
  }
  return kDefaultPolicy;
}

}  // namespace mtg
