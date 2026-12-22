#pragma once
#include <cstdint>

#include "game.h"
#include "haptic_map.h"
#include "history.h"
#include "pending.h"
#include "persist.h"

namespace mtg {

enum class Screen : uint8_t { Boot, Setup, Table, Detail, Menu };
enum class SetupStep : uint8_t { SameAsLast, Format, CustomLife, Players };
enum class MenuItem : uint8_t { Undo, NewGame, NewSetup, Brightness, Haptics, Home, Close };

struct Effects {
  HapticEvent haptics[4] = {}; uint8_t hapticCount = 0;
  bool redraw = false, saveDirty = false, saveNow = false;
  bool goHome = false;  // the host should leave the app for the home screen
  // Keeps haptics[] ordered by priority, highest first:
  // Lethal > Double > Warn > Confirm > Select > Bump > Tick. Duplicates are skipped; when all 4 slots
  // are full the lowest-priority event is dropped.
  // The main loop plays only haptics[0] per Effects — the most important event — so a DRV2605 GO
  // never cuts off Lethal/Double.
  void haptic(HapticEvent e);
};

constexpr uint32_t kDetailTimeoutMs = 5000;
constexpr uint32_t kNewGameUndoMs = 10000, kMenuTimeoutMs = 10000;

class App {
 public:
  App(const SavedData& loaded, uint32_t nowMs);  // hasGame -> Boot, otherwise Setup
  Effects onTap(int16_t x, int16_t y, uint32_t nowMs);
  Effects onLongPress(int16_t x, int16_t y, uint32_t nowMs);
  Effects onHoldTick(uint32_t nowMs);
  Effects onCenterHold(uint32_t nowMs);
  Effects onEncoder(int16_t detents, uint32_t nowMs);
  Effects onTimer(uint32_t nowMs);  // commit after 2 s, detail timeout, windows
  Effects flush(uint32_t nowMs);    // commit pending change + saveNow (before dimming/deep sleep)
  Effects undo(uint32_t nowMs);
  // view model
  Screen screen() const { return screen_; }
  const GameState& game() const { return game_; }
  int8_t selectedSeat() const { return selectedSeat_; }  // -1 = none
  const Pending& pending() const { return pending_; }
  uint8_t detailSeat() const { return detailSeat_; }
  uint8_t detailCounterCount() const;  // 1 + (Commander ? players-1 : 0)
  uint8_t detailCounter() const { return detailCounter_; }
  Target detailTarget(uint8_t counterIdx) const;  // 0 = Poison; i>=1 = Commander from source (detailSeat+i)%players
  bool bootContinueSelected() const { return bootContinue_; }
  SetupStep setupStep() const { return setupStep_; }
  bool setupSameSelected() const { return setupSame_; }  // SameAsLast step: true = "Same as last", false = "Change"
  GameConfig draftConfig() const { return draft_; }
  const GameConfig& lastConfig() const { return lastConfig_; }  // shown on "Same as last"
  MenuItem menuItem() const { return menuItem_; }
  bool adjustingBrightness() const { return adjustingBrightness_; }
  bool newGameUndoVisible(uint32_t nowMs) const;
  const Settings& settings() const { return settings_; }
  void setSettings(const Settings& s) { settings_ = s; }  // shared settings, written by the host on enter
  SavedData toSaved() const;
  // for tests: start a game directly
  void startGameForTest(const GameConfig& c, uint32_t nowMs);

 private:
  void commit(Effects& fx);
  void enterTable(Effects& fx);
  Effects tableTap(int16_t x, int16_t y, uint32_t nowMs);
  Effects detailTap(int16_t x, int16_t y);
  Effects adjustPending(int16_t detents, uint32_t nowMs);
  void startGame(const GameConfig& cfg, uint32_t nowMs, Effects& fx);
  void enterSetup(Effects& fx);
  void leaveMenu(Effects& fx);
  void dropInvalidSelection();
  Effects bootTap();
  Effects setupTap(uint32_t nowMs);
  Effects menuTap(uint32_t nowMs);
  Effects setupEncoder(int16_t detents);
  Effects menuEncoder(int16_t detents, uint32_t nowMs);

  Settings settings_;
  GameConfig lastConfig_;
  bool hasGame_;
  GameState game_;
  Screen screen_;
  int8_t selectedSeat_ = -1;
  uint8_t detailSeat_ = 0;
  uint8_t detailCounter_ = 0;
  uint32_t lastInputMs_ = 0;
  Pending pending_;
  History history_;
  bool bootContinue_ = true;
  SetupStep setupStep_ = SetupStep::SameAsLast;
  bool setupSame_ = true;
  GameConfig draft_;
  MenuItem menuItem_ = MenuItem::Undo;
  bool adjustingBrightness_ = false;
  uint32_t menuLastInputMs_ = 0;
  bool newGameUndoOpen_ = false;
  uint32_t newGameUndoStartMs_ = 0;
  // Set when a new game replaced a running one and no commit has happened since, i.e. the next history
  // pop restores the previous game; that pop also restores lastConfig_ to prevLastConfig_.
  bool popRestoresLastConfig_ = false;
  GameConfig prevLastConfig_{};
};

}  // namespace mtg
