// Pins og konstanter for Waveshare ESP32-S3-Knob-Touch-LCD-1.8 (kun ESP32-S3-siden).
//
// Kilder:
//   [S] Waveshare-diagram, ark 2_ESP32S3-R8, 1_LCD&POWER, 4_OTHER, 5_DAC
//   [D] Waveshare Arduino-demo (ESP32-S3-Knob-Touch-LCD-1.8-Demo/Arduino/examples)
// Værdier markeret VERIFY bekræftes på boardet med env "bringup" (opgave 2).
#pragma once
#include <stdint.h>

// --- Skærm: ST77916, QSPI, 360x360 -----------------------------------------
constexpr int PIN_LCD_SCK = 13;  // [S] LCD_QSPI_SCL, [D] lcd_config.h
constexpr int PIN_LCD_CS = 14;   // [S] LCD_QSPI_CS
constexpr int PIN_LCD_D0 = 15;   // [S] LCD_QSPI_D0
constexpr int PIN_LCD_D1 = 16;   // [S] LCD_QSPI_D1
constexpr int PIN_LCD_D2 = 17;   // [S] LCD_QSPI_D2
constexpr int PIN_LCD_D3 = 18;   // [S] LCD_QSPI_D3
constexpr int PIN_LCD_RST = 21;  // [S] LCD_RST
constexpr int PIN_BL = 47;       // [S] LCD_BLK via MOSFET Q1, aktiv høj. [D] LEDC 50 kHz, 8 bit
constexpr int LCD_WIDTH = 360;
constexpr int LCD_HEIGHT = 360;

// --- Touch: CST816D og haptik: DRV2605L deler I2C-bus ------------------------
constexpr int PIN_TP_SDA = 11;   // [S] TP_SDA = HAPTIC_SDA, 5k1 pull-up
constexpr int PIN_TP_SCL = 12;   // [S] TP_SCL = HAPTIC_SCL, 5k1 pull-up
constexpr int PIN_TP_INT = 9;    // [S] TP_INT (RTC-GPIO)
constexpr int PIN_TP_RST = 10;   // [S] TP_RST
constexpr uint8_t TP_I2C_ADDR = 0x15;  // [D] EXAMPLE_TOUCH_ADDR
constexpr bool TP_SWAP_XY = false;     // [D] ingen rotation: x=tp_x, y=tp_y. VERIFY
constexpr bool TP_MIRROR_X = false;    // VERIFY
constexpr bool TP_MIRROR_Y = false;    // VERIFY
constexpr int PIN_HAPTIC_SDA = PIN_TP_SDA;
constexpr int PIN_HAPTIC_SCL = PIN_TP_SCL;
// [S] HAPTIC_EN er fast på 3V3, HAPTIC_TRIG fast på GND: kun I2C-trigger.
// [S] Motorforbindelserne hedder LRA_N/LRA_P, men [D] bruger ERM-bibliotek 1. VERIFY
constexpr bool HAPTIC_IS_LRA = true;

// --- Encoder (uden trykknap) -------------------------------------------------
constexpr int PIN_ENC_A = 8;     // [S] EC1_A, 10k pull-up (R60)
constexpr int PIN_ENC_B = 7;     // [S] EC1_B, 10k pull-up (R59)
// Ikke kvadratur: et hak med uret giver én lav puls på A (+1), mod uret én på B (-1).
// [D] bidi_switch_knob.c: aflæs hvert 3. ms, tæl når linjen går høj efter >= 2 lave aflæsninger.
// [HW] 2026-12-21: kvadratur-dekodning gav +1/-1 pr. hak, dvs. netto 0.
constexpr uint32_t ENC_POLL_US = 3000;
constexpr uint8_t ENC_DEBOUNCE_TICKS = 2;

// --- Strøm -------------------------------------------------------------------
// [S] BATT_ADC måler 5V-skinnen gennem 10k/10k, ikke batteriet direkte. VERIFY
constexpr int PIN_BAT_ADC = 1;   // ADC1_CH0
constexpr float BAT_DIVIDER = 2.0f;
constexpr int PIN_USB_DETECT = -1;  // [S] ingen VBUS-detektering på S3-siden

// --- Deep sleep-vækning ------------------------------------------------------
constexpr bool TP_INT_IS_RTC = true;  // GPIO0–21 er RTC-GPIO på ESP32-S3
constexpr bool ENC_IS_RTC = true;
