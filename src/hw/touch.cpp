#include <Arduino.h>
#include <Wire.h>
#include <driver/rtc_io.h>

#include <utility>

#include "board/pins.h"
#include "hw/hw.h"

namespace hw {

bool touchBegin() {
  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, LOW);
  delay(10);
  digitalWrite(PIN_TP_RST, HIGH);
  delay(50);
  Wire.begin(PIN_TP_SDA, PIN_TP_SCL, 400000);
  rtc_gpio_deinit(static_cast<gpio_num_t>(PIN_TP_INT));  // tilbage til digital GPIO efter deep sleep
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  Wire.beginTransmission(TP_I2C_ADDR);
  Wire.write(0x00);
  Wire.write(0x00);  // normal tilstand, som i Waveshares demo
  return Wire.endTransmission() == 0;
}

bool touchRead(int16_t& x, int16_t& y) {
  uint8_t d[7] = {0};
  Wire.beginTransmission(TP_I2C_ADDR);
  Wire.write(0x00);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(static_cast<int>(TP_I2C_ADDR), 7) != 7) return false;
  for (uint8_t& b : d) b = static_cast<uint8_t>(Wire.read());
  if (d[2] == 0) return false;
  int16_t rx = static_cast<int16_t>(((d[3] & 0x0F) << 8) | d[4]);
  int16_t ry = static_cast<int16_t>(((d[5] & 0x0F) << 8) | d[6]);
  if (TP_SWAP_XY) std::swap(rx, ry);
  if (TP_MIRROR_X) rx = LCD_WIDTH - 1 - rx;
  if (TP_MIRROR_Y) ry = LCD_HEIGHT - 1 - ry;
  x = rx;
  y = ry;
  return true;
}

}  // namespace hw
