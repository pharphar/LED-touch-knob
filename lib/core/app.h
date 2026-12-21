#pragma once
#include <cstdint>

#include "game.h"
#include "haptic_map.h"
#include "history.h"
#include "pending.h"
#include "persist.h"

namespace mtg {

enum class Screen : uint8_t { Boot, Setup, Table, Detail, Menu };

struct Effects {
  HapticEvent haptics[4] = {}; uint8_t hapticCount = 0;
  bool redraw = false, saveDirty = false, saveNow = false;
  void haptic(HapticEvent e);  // appends if there is room; drops a Tick if one is already present
};

constexpr uint32_t kDetailTimeoutMs = 5000;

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
  SavedData toSaved() const;
  // for tests: start a game directly
  void startGameForTest(const GameConfig& c, uint32_t nowMs);

 private:
  void commit(Effects& fx);
  void enterTable(Effects& fx);
  Effects tableTap(int16_t x, int16_t y);
  Effects detailTap(int16_t x, int16_t y);
  Effects adjustPending(int16_t detents, uint32_t nowMs);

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
};

}  // namespace mtg
