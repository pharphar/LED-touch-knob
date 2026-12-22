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
// Alarm: effekt 47 to gange giver ca. 200 ms. Bit 7 = ventetid i enheder af 10 ms.
// Alle 8 slots er brugt, så der skal ingen 0-terminator til.
constexpr uint8_t kAlarmBuzz = 47;
constexpr uint8_t kAlarmGap = 0x80 | 20;  // 200 ms
constexpr uint8_t kAlarmSequence[8] = {kAlarmBuzz, kAlarmBuzz, kAlarmGap,  kAlarmBuzz,
                                       kAlarmBuzz, kAlarmGap,  kAlarmBuzz, kAlarmBuzz};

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

void hapticsPlayAlarm() {
  if (!ok) return;
  drv.stop();
  for (uint8_t slot = 0; slot < sizeof kAlarmSequence; ++slot) {
    drv.setWaveform(slot, kAlarmSequence[slot]);
  }
  drv.go();
}

}  // namespace hw
