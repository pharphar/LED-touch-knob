#pragma once
#include <cstdint>

#include "geometry.h"

namespace mtg {

// Menuen: hold midten i 1 s med et tik hvert 250 ms (ændret fra 2 s efter test på boardet).
constexpr uint32_t kLongPressMs = 600, kCenterHoldMs = 1000, kHoldTickMs = 250;
static_assert(kCenterHoldMs == 4 * kHoldTickMs, "the hold ring has 3 ticks + CenterHold");
constexpr int16_t kMoveTolerancePx = 20;

enum class GestureType : uint8_t { None, Tap, LongPress, HoldTick, CenterHold };
struct Gesture {
  GestureType type;
  int16_t x, y;  // press-start coordinates
};

class GestureDetector {
 public:
  explicit GestureDetector(int16_t centerRadius = kCenterZoneR) : centerRadius_(centerRadius) {}
  Gesture update(bool pressed, int16_t x, int16_t y, uint32_t nowMs);
  void swallowUntilRelease();  // used when a press has woken the screen
  // Progress of the current centre press: HoldTicks fired so far (0..3), 4 once CenterHold fired.
  // 0 when not pressed, not a centre press, cancelled by movement, or swallowing.
  uint8_t holdTicks() const;

 private:
  bool active_ = false, swallowing_ = false, center_ = false, cancelled_ = false;
  bool longFired_ = false, centerHoldFired_ = false;
  uint8_t ticksFired_ = 0;
  int16_t centerRadius_;
  int16_t startX_ = 0, startY_ = 0;
  uint32_t startMs_ = 0;
};

}  // namespace mtg
