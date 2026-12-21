#include "input.h"

#include "geometry.h"

namespace mtg {

void GestureDetector::swallowUntilRelease() {
  swallowing_ = true;
  active_ = false;
}

uint8_t GestureDetector::holdTicks() const {
  if (swallowing_ || !active_ || !center_ || cancelled_) return 0;
  return centerHoldFired_ ? 4 : ticksFired_;
}

Gesture GestureDetector::update(bool pressed, int16_t x, int16_t y, uint32_t nowMs) {
  if (swallowing_) {
    if (!pressed) swallowing_ = false;
    return {GestureType::None, x, y};
  }

  if (!pressed) {
    if (!active_) return {GestureType::None, x, y};
    active_ = false;
    bool tap = !cancelled_ && static_cast<uint32_t>(nowMs - startMs_) < kLongPressMs;
    return {tap ? GestureType::Tap : GestureType::None, startX_, startY_};
  }

  if (!active_) {
    active_ = true;
    startX_ = x;
    startY_ = y;
    startMs_ = nowMs;
    center_ = inCenterZone(x, y);
    cancelled_ = longFired_ = centerHoldFired_ = false;
    ticksFired_ = 0;
  }

  const Gesture none{GestureType::None, startX_, startY_};
  int32_t dx = x - startX_, dy = y - startY_;
  if (dx * dx + dy * dy > static_cast<int32_t>(kMoveTolerancePx) * kMoveTolerancePx) cancelled_ = true;
  if (cancelled_) return none;

  uint32_t elapsed = static_cast<uint32_t>(nowMs - startMs_);
  if (center_) {
    if (ticksFired_ < 3 && elapsed >= (ticksFired_ + 1u) * kHoldTickMs) {
      ++ticksFired_;
      return {GestureType::HoldTick, startX_, startY_};
    }
    if (!centerHoldFired_ && elapsed >= kCenterHoldMs) {
      centerHoldFired_ = true;
      return {GestureType::CenterHold, startX_, startY_};
    }
  } else if (!longFired_ && elapsed >= kLongPressMs) {
    longFired_ = true;
    return {GestureType::LongPress, startX_, startY_};
  }
  return none;
}

}  // namespace mtg
