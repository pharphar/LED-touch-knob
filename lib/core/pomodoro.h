#pragma once
#include <cstdint>

#include "haptic_map.h"
#include "persist.h"
#include "power.h"

namespace mtg {

enum class Phase : uint8_t { Focus, Break, LongBreak };
enum class PomoState : uint8_t { Waiting, Running, Paused, Alarm };
enum class PomoScreen : uint8_t { Timer, Menu };
enum class PomoItem : uint8_t {
  Skip, Stop, Focus, Break, LongBreak, Rounds, Alarm, ResetCount, Brightness, Haptics, Home, Close
};
struct PomoConfig { uint8_t focusMin, breakMin, longMin, rounds; bool alarm; };
PomoConfig defaultPomoConfig();  // 25, 5, 15, 4, true

constexpr uint8_t kPomoMinMinutes = 1, kPomoMaxMinutes = 90;
constexpr uint8_t kPomoMinRounds = 2, kPomoMaxRounds = 6;
constexpr uint32_t kAlarmRepeatMs = 30000, kAlarmMaxMs = 300000;
constexpr uint32_t kPomoMenuTimeoutMs = 10000, kPomoSaveIntervalMs = 60000;
constexpr uint32_t kPomoRunningDimMs = 60000;

struct PomoSaved;  // pomo_persist.h

struct PomoEffects {
  HapticEvent haptic = HapticEvent::Tick; bool hasHaptic = false;
  bool alarm = false;  // play the alarm pattern now (only if config.alarm)
  bool wake = false;   // turn the screen on (the alarm starts or repeats)
  bool saveDirty = false, saveNow = false;
  bool goHome = false;
  bool endPress = false;  // the input silenced the alarm: the rest of this press is ignored
};

// A period that ends moves straight on to the next one: in Alarm, phase() and periodMs() describe the
// period that the next start will run.
class Pomodoro {
 public:
  Pomodoro(const PomoConfig& c, uint32_t nowMs);  // Waiting for a Focus
  PomoEffects onTap(uint32_t nowMs);              // Timer: start/pause/resume/start next; Menu: select
  PomoEffects onEncoder(int16_t d, uint32_t nowMs);
  PomoEffects onCenterHold(uint32_t nowMs);  // opens the menu
  PomoEffects onHoldTick(uint32_t nowMs);
  PomoEffects onLongPress(uint32_t nowMs);  // outside the number: only silences a ringing alarm
  PomoEffects onTimer(uint32_t nowMs);  // period end, alarm repeat, menu timeout, save every minute
  // Leaving the app: Running -> Paused and closes the menu; saveNow only if something changed. A period
  // that has already run out still ends in Alarm, but without wake/alarm on the way out.
  PomoEffects leave(uint32_t nowMs);
  // Power loss: a running period is saved as Paused, an ended one as Waiting for the next.
  PomoSaved toSaved(uint32_t nowMs) const;
  static Pomodoro fromSaved(const PomoSaved& s, uint32_t nowMs);  // never Running or Alarm
  // view model
  PomoScreen screen() const { return screen_; }
  PomoState state() const { return state_; }
  Phase phase() const { return phase_; }
  uint32_t remainingMs(uint32_t nowMs) const;  // Waiting: length of the next period
  uint32_t periodMs() const;                   // full length of the current period (for the ring)
  uint32_t overtimeMs(uint32_t nowMs) const;   // only in Alarm
  uint8_t roundDone() const;                   // finished work periods in this round (rounds in a LongBreak)
  uint16_t completedCount() const { return completed_; }
  const PomoConfig& config() const { return config_; }
  PomoItem menuItem() const { return menuItem_; }
  bool editing() const { return editing_; }
  bool alarmSilenced() const { return silenced_; }  // the first input in Alarm has been used
  // shared settings are shown in the menu but owned by the host
  void setSys(uint8_t brightnessStep, bool haptics);
  uint8_t brightnessStep() const { return brightnessStep_; }
  bool haptics() const { return haptics_; }

 private:
  bool expire(uint32_t nowMs, PomoEffects& fx);  // true if the running period ended now
  bool silence(PomoEffects& fx);                 // true if this input was used to silence the alarm
  void start(uint32_t lengthMs, uint32_t nowMs);
  void pause(uint32_t nowMs);
  void advance(bool finished);
  void wait();
  void closeMenu(PomoEffects& fx);
  void menuTap(PomoEffects& fx);
  bool editSavesPomo() const { return menuItem_ != PomoItem::Brightness; }  // brightness is in sys
  uint8_t phaseMinutes() const;

  PomoConfig config_;
  PomoState state_ = PomoState::Waiting;
  PomoScreen screen_ = PomoScreen::Timer;
  Phase phase_ = Phase::Focus;
  uint8_t overrideMin_ = 0;  // one-off length of the waiting period, 0 = none
  uint32_t lengthMs_ = 0;    // Running/Paused
  uint32_t endMs_ = 0;       // Running; kept in Alarm as the period end
  uint32_t pausedMs_ = 0;    // Paused: time left
  uint32_t lastSaveMs_ = 0;
  uint8_t roundDone_ = 0;
  uint16_t completed_ = 0;
  bool silenced_ = false;
  uint32_t alarmSlot_ = 0;  // last kAlarmRepeatMs interval that was signalled
  PomoItem menuItem_ = PomoItem::Skip;
  bool editing_ = false;
  uint32_t menuLastInputMs_ = 0;
  uint8_t brightnessStep_ = kDefaultBrightnessStep;
  bool haptics_ = true;
};

// Spec §6: Running dims after 1 min; no deep sleep while Running or Paused. The screen may not turn off
// while the alarm is ringing (Alarm, not silenced, overtime < kAlarmMaxMs); after that Alarm is as Waiting.
PowerPolicy pomoPolicy(const Pomodoro& p, uint32_t nowMs);

}  // namespace mtg
