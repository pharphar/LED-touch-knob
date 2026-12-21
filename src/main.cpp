// Pladsholder: opgave 13 skriver hovedløkken. Indtil da viser firmwaren kun en sort skærm.
#include <Arduino.h>
#include <lvgl.h>

#include "hw/hw.h"

void setup() {
  hw::backlightBegin();
  hw::displayBegin();
  hw::backlightSet(mtg::brightnessPercent(mtg::kDefaultBrightnessStep));
}

void loop() {
  lv_timer_handler();
  delay(5);
}
