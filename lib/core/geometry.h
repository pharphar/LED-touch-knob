#pragma once
#include <cstdint>

namespace mtg {

constexpr int16_t kCenterXY = 180, kCenterZoneR = 65;
constexpr int8_t kHitCenter = -1;

// Angles in degrees, 0 = bottom (6 o'clock), increasing clockwise on screen. Seat 0 sits at the bottom.
int16_t seatAngleDeg(uint8_t seat, uint8_t players);                         // seat*360/players; 0 if players == 0
int8_t ringHitTest(int16_t x, int16_t y, uint8_t count, int16_t offsetDeg);  // kHitCenter or 0..count-1; kHitCenter if count == 0
int8_t hitTest(int16_t x, int16_t y, uint8_t players);                       // ringHitTest(x,y,players,0)
bool inCenterZone(int16_t x, int16_t y, int16_t radius);
bool inCenterZone(int16_t x, int16_t y);  // radius kCenterZoneR

}  // namespace mtg
