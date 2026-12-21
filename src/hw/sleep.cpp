#include <Arduino.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

#include "board/pins.h"
#include "hw/hw.h"

namespace hw {

void lightSleepEnter() {
  backlightSet(0);
  displayOff();
  setCpuFrequencyMhz(80);
}

void lightSleepExit() {
  setCpuFrequencyMhz(240);
  displayOn();
}

void deepSleepEnter() {
  backlightSet(0);
  displayOff();
  uint64_t mask = 0;
  if (TP_INT_IS_RTC) {
    mask |= 1ULL << PIN_TP_INT;
    rtc_gpio_pullup_en(static_cast<gpio_num_t>(PIN_TP_INT));  // intern pull-up holdes i dvale
    rtc_gpio_pulldown_dis(static_cast<gpio_num_t>(PIN_TP_INT));
  }
  if (ENC_IS_RTC) mask |= (1ULL << PIN_ENC_A) | (1ULL << PIN_ENC_B);  // 10k pull-ups på printet
  if (mask) {
    esp_sleep_pd_config(ESP_PD_DOMAIN_RTC_PERIPH, ESP_PD_OPTION_ON);
    esp_sleep_enable_ext1_wakeup(mask, ESP_EXT1_WAKEUP_ANY_LOW);
  }
  esp_deep_sleep_start();
}

}  // namespace hw
