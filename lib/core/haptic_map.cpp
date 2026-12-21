#include "haptic_map.h"

namespace mtg {

uint8_t effectId(HapticEvent e) {
  switch (e) {
    case HapticEvent::Tick: return 24;
    case HapticEvent::Select: return 4;
    case HapticEvent::Double: return 10;
    case HapticEvent::Bump: return 7;
    case HapticEvent::Confirm: return 1;
    case HapticEvent::Lethal: return 47;
    case HapticEvent::Warn: return 12;
  }
  return 0;
}

uint16_t durationHintMs(HapticEvent e) { return e == HapticEvent::Lethal ? 400 : 0; }

bool shouldPlay(HapticEvent e, bool enabled, bool driverBusy) {
  if (!enabled) return false;
  if (e == HapticEvent::Tick && driverBusy) return false;
  return true;
}

}  // namespace mtg
