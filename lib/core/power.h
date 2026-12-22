#pragma once
#include <cstdint>

namespace mtg {

constexpr uint32_t kDimAfterMs = 180000, kSleepAfterMs = 900000, kDeepAfterSleepMs = 3600000;
constexpr uint32_t kWakeGraceMs = 500;
constexpr uint8_t kDimmedPercent = 30;

enum class PowerState : uint8_t { Active, Dimmed, Sleep, DeepSleep };

// Hvad den aktive app tillader. Sleep kræver altid batteridrift.
struct PowerPolicy { uint32_t dimAfterMs; bool sleepOnBattery; bool deepSleepAllowed; };
constexpr PowerPolicy kDefaultPolicy{kDimAfterMs, true, true};  // MTG og startskærm

class PowerManager {
 public:
  explicit PowerManager(uint32_t nowMs) : lastInput_(nowMs) {}
  bool onInput(uint32_t nowMs);  // true = input is consumed (woke the device, or within grace)
  PowerState update(uint32_t nowMs, bool onUsb) { return update(nowMs, onUsb, kDefaultPolicy); }
  PowerState update(uint32_t nowMs, bool onUsb, const PowerPolicy& p);
  void wake(uint32_t nowMs);  // Active without wake grace: the next real input is not consumed
  PowerState state() const { return state_; }
  uint8_t backlightPercent(uint8_t userPercent) const;

 private:
  PowerState state_ = PowerState::Active;
  uint32_t lastInput_;
  uint32_t sleepStart_ = 0;
  uint32_t wakeAt_ = 0;
  bool woke_ = false;
};

int8_t lipoPercent(uint16_t millivolts);

enum class BatteryEvent : uint8_t { None, Warn15, Critical5 };

class BatteryMonitor {
 public:
  BatteryEvent update(int8_t percent, bool charging);  // percent -1 = unknown -> None
  int8_t percent() const { return percent_; }
  bool charging() const { return charging_; }
  bool showArc() const { return percent_ >= 0 && percent_ < 20; }
  bool arcRed() const { return percent_ >= 0 && percent_ <= 15; }
  bool showChargeBanner() const { return percent_ >= 0 && percent_ <= 5 && !charging_; }

 private:
  int8_t percent_ = -1;
  bool charging_ = false;
  bool warnArmed_ = true;
  bool critArmed_ = true;
};

}  // namespace mtg
