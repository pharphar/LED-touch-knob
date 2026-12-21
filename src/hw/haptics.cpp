#include <Adafruit_DRV2605.h>
#include <Wire.h>

#include "board/pins.h"
#include "hw/hw.h"

namespace hw {
namespace {

Adafruit_DRV2605 drv;
bool ok = false;
// Lethal: effekt 47 gentaget for at nå ca. 400 ms (mtg::durationHintMs). Kalibreres på boardet.
constexpr uint8_t kLethalRepeats = 4;
constexpr uint8_t kRegGo = 0x0C;

}  // namespace

bool hapticsBegin() {
  ok = drv.begin(&Wire);
  if (!ok) return false;
  if (HAPTIC_IS_LRA) {
    drv.useLRA();
    drv.selectLibrary(6);
  } else {
    drv.useERM();
    drv.selectLibrary(1);
  }
  drv.setMode(DRV2605_MODE_INTTRIG);
  return true;
}

bool hapticsBusy() { return ok && (drv.readRegister8(kRegGo) & 0x01); }

void hapticsPlay(mtg::HapticEvent e, bool enabled) {
  if (!ok || !mtg::shouldPlay(e, enabled, hapticsBusy())) return;
  const uint8_t id = mtg::effectId(e);
  uint8_t slot = 0;
  const uint8_t repeats = mtg::durationHintMs(e) > 0 ? kLethalRepeats : 1;
  drv.stop();
  for (; slot < repeats; ++slot) drv.setWaveform(slot, id);
  drv.setWaveform(slot, 0);
  drv.go();
}

}  // namespace hw
