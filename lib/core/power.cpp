#include "power.h"

namespace mtg {

bool PowerManager::onInput(uint32_t nowMs) {
  if (state_ != PowerState::Active) {
    state_ = PowerState::Active;
    woke_ = true;
    wakeAt_ = nowMs;
    lastInput_ = nowMs;
    return true;
  }
  bool consumed = woke_ && (uint32_t)(nowMs - wakeAt_) < kWakeGraceMs;
  lastInput_ = nowMs;
  return consumed;
}

void PowerManager::wake(uint32_t nowMs) {
  state_ = PowerState::Active;
  woke_ = false;
  lastInput_ = nowMs;
}

PowerState PowerManager::update(uint32_t nowMs, bool onUsb, const PowerPolicy& p) {
  // USB plugged in while the screen is off: it comes back dimmed, as if it had just dimmed.
  if (state_ == PowerState::Sleep && onUsb) {
    state_ = PowerState::Dimmed;
    lastInput_ = nowMs - p.dimAfterMs;
  }
  uint32_t idle = (uint32_t)(nowMs - lastInput_);
  if (state_ == PowerState::Active && idle >= p.dimAfterMs) state_ = PowerState::Dimmed;
  if ((state_ == PowerState::Active || state_ == PowerState::Dimmed) &&
      p.sleepOnBattery && !onUsb && idle >= kSleepAfterMs) {
    state_ = PowerState::Sleep;
    sleepStart_ = nowMs;
  } else if (state_ == PowerState::Sleep && p.deepSleepAllowed && !onUsb &&
             (uint32_t)(nowMs - sleepStart_) >= kDeepAfterSleepMs) {
    state_ = PowerState::DeepSleep;
  }
  return state_;
}

uint8_t PowerManager::backlightPercent(uint8_t userPercent) const {
  switch (state_) {
    case PowerState::Active: return userPercent;
    case PowerState::Dimmed: return userPercent < kDimmedPercent ? userPercent : kDimmedPercent;
    default: return 0;
  }
}

int8_t lipoPercent(uint16_t mv) {
  struct Pt { uint16_t mv; uint8_t pct; };
  static const Pt kTable[] = {{3300, 0},  {3500, 5},  {3600, 15}, {3700, 30}, {3800, 50},
                              {3900, 65}, {4000, 80}, {4100, 90}, {4200, 100}};
  constexpr int n = sizeof(kTable) / sizeof(kTable[0]);
  if (mv <= kTable[0].mv) return 0;
  if (mv >= kTable[n - 1].mv) return 100;
  for (int i = 1; i < n; i++) {
    if (mv <= kTable[i].mv) {
      int dmv = kTable[i].mv - kTable[i - 1].mv;
      int dp = kTable[i].pct - kTable[i - 1].pct;
      return (int8_t)(kTable[i - 1].pct + (mv - kTable[i - 1].mv) * dp / dmv);
    }
  }
  return 100;
}

BatteryEvent BatteryMonitor::update(int8_t percent, bool charging) {
  percent_ = percent;
  charging_ = charging;
  if (percent < 0) return BatteryEvent::None;
  if (charging || percent >= 20) {
    warnArmed_ = true;
    critArmed_ = true;
    if (charging) return BatteryEvent::None;
  }
  if (percent <= 5 && critArmed_) {
    critArmed_ = false;
    warnArmed_ = false;
    return BatteryEvent::Critical5;
  }
  if (percent <= 15 && warnArmed_) {
    warnArmed_ = false;
    return BatteryEvent::Warn15;
  }
  return BatteryEvent::None;
}

}  // namespace mtg
