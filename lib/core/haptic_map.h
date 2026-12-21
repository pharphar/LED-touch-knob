#pragma once
#include <cstdint>

namespace mtg {

enum class HapticEvent : uint8_t { Tick, Select, Double, Bump, Confirm, Lethal, Warn };

uint8_t effectId(HapticEvent e);         // ROM effect ID for the haptic driver
uint16_t durationHintMs(HapticEvent e);  // Lethal: 400, otherwise 0 (= single ROM effect)
bool shouldPlay(HapticEvent e, bool enabled, bool driverBusy);  // ticks are dropped while busy

}  // namespace mtg
