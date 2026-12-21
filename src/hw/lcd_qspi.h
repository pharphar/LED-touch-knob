// Minimal ST77916-driver over QSPI (esp_lcd panel IO), uden LVGL.
// Init-sekvensen er registerværdierne fra Waveshares demo (lcd_bsp.c).
#pragma once
#include <stdint.h>

namespace hw {

// Initialiserer SPI-bus, panel-IO, reset og init-sekvens. false ved fejl.
bool lcdBegin();

// Fylder rektanglet [x0,x1] x [y0,y1] (inklusive) med én RGB565-farve.
void lcdFill(int x0, int y0, int x1, int y1, uint16_t rgb565);

// Skriver et område med pixels (RGB565, rækkevis, w*h stk.).
void lcdBlit(int x0, int y0, int x1, int y1, const uint16_t* pixels);

// Display on/off (0x29/0x28) til dvale.
void lcdDisplayOn(bool on);

constexpr uint16_t rgb565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

}  // namespace hw
