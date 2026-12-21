#pragma once
#include <cstdint>

namespace mtg {

constexpr uint32_t kLongPressMs = 600, kCenterHoldMs = 2000, kHoldTickMs = 500;
constexpr int16_t kMoveTolerancePx = 20;

enum class GestureType : uint8_t { None, Tap, LongPress, HoldTick, CenterHold };
struct Gesture {
  GestureType type;
  int16_t x, y;  // press-start coordinates
};

class GestureDetector {
 public:
  Gesture update(bool pressed, int16_t x, int16_t y, uint32_t nowMs);
  void swallowUntilRelease();  // used when a press has woken the screen
  // Progress of the current centre press: HoldTicks fired so far (0..3), 4 once CenterHold fired.
  // 0 when not pressed, not a centre press, cancelled by movement, or swallowing.
  uint8_t holdTicks() const;

 private:
  bool active_ = false, swallowing_ = false, center_ = false, cancelled_ = false;
  bool longFired_ = false, centerHoldFired_ = false;
  uint8_t ticksFired_ = 0;
  int16_t startX_ = 0, startY_ = 0;
  uint32_t startMs_ = 0;
};

}  // namespace mtg
