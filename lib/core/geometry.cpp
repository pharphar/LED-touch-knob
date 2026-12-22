#include "geometry.h"

#include <cmath>

namespace mtg {

int16_t seatAngleDeg(uint8_t seat, uint8_t players) {
  if (players == 0) return 0;
  return static_cast<int16_t>(seat * 360 / players);
}

bool inCenterZone(int16_t x, int16_t y, int16_t radius) {
  int32_t dx = x - kCenterXY, dy = y - kCenterXY;
  return dx * dx + dy * dy < static_cast<int32_t>(radius) * radius;
}

bool inCenterZone(int16_t x, int16_t y) { return inCenterZone(x, y, kCenterZoneR); }

int8_t ringHitTest(int16_t x, int16_t y, uint8_t count, int16_t offsetDeg) {
  if (count == 0 || inCenterZone(x, y)) return kHitCenter;
  const double kRadToDeg = 180.0 / 3.14159265358979323846;
  double angle = std::atan2(-static_cast<double>(x - kCenterXY), static_cast<double>(y - kCenterXY)) * kRadToDeg;
  if (angle < 0) angle += 360.0;
  double shifted = std::fmod(angle - offsetDeg + 360.0 * 2 + 180.0 / count, 360.0);
  int sector = static_cast<int>(std::floor(shifted / (360.0 / count)));
  if (sector >= count) sector = count - 1;
  return static_cast<int8_t>(sector);
}

int8_t hitTest(int16_t x, int16_t y, uint8_t players) { return ringHitTest(x, y, players, 0); }

}  // namespace mtg
