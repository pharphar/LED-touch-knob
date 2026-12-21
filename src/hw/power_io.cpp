// Baggrundslys og strømmåling.
#include <Arduino.h>

#include "board/pins.h"
#include "hw/hw.h"
#include "power.h"

namespace hw {
namespace {

constexpr uint32_t kUsbRailMv = 4500;    // skinne over 4,5 V = USB tilsluttet. VERIFY på batteri
constexpr uint32_t kMinPlausibleMv = 2500;  // under dette er målingen meningsløs

uint32_t railMv() {
  if (PIN_BAT_ADC < 0) return 0;
  uint32_t sum = 0;
  for (int i = 0; i < 8; ++i) sum += analogReadMilliVolts(PIN_BAT_ADC);
  return static_cast<uint32_t>(sum / 8 * BAT_DIVIDER);
}

}  // namespace

void backlightBegin() {
  ledcAttach(PIN_BL, 50000, 8);
  backlightSet(0);
}

void backlightSet(uint8_t percent) {
  if (percent > 100) percent = 100;
  ledcWrite(PIN_BL, static_cast<uint32_t>(percent) * 255 / 100);
}

bool batteryAvailable() { return PIN_BAT_ADC >= 0; }

bool usbPowered() {
  if (PIN_USB_DETECT >= 0) return digitalRead(PIN_USB_DETECT) == HIGH;
  return railMv() >= kUsbRailMv;
}

// Ingen ladestatus-pin: på USB antages det, at der lades.
bool charging() { return usbPowered(); }

int8_t batteryPercent() {
  if (!batteryAvailable()) return -1;
  const uint32_t mv = railMv();
  if (mv < kMinPlausibleMv || mv >= kUsbRailMv) return -1;  // på USB kan batteriet ikke måles
  return mtg::lipoPercent(static_cast<uint16_t>(mv));
}

}  // namespace hw
