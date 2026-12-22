// Farver og fonte (spec §10). Rød bruges kun til dødelig tilstand og batteribuen ved 15 %.
#pragma once
#include <lvgl.h>
#include <stdint.h>

LV_FONT_DECLARE(num_110)
LV_FONT_DECLARE(num_90)
LV_FONT_DECLARE(num_72)
LV_FONT_DECLARE(num_48)
LV_IMAGE_DECLARE(img_poison);
LV_IMAGE_DECLARE(icon_mtg);       // app-ikoner, 96x96 A8 (spec pomodoro §2)
LV_IMAGE_DECLARE(icon_pomodoro);

namespace ui {

constexpr uint32_t kSeatHex[4] = {0xE69F00, 0x56B4E9, 0x009E73, 0xCC79A7};  // Okabe-Ito
constexpr uint32_t kLethalHex = 0x8B0000;
constexpr uint32_t kBatteryLowHex = 0xD00000;  // kun batteribuen ved 15 %
constexpr uint32_t kPoisonHex = 0xB8B8B8;      // neutral grå til poison-tælleren
constexpr uint32_t kTextDimHex = 0x9A9A9A;
constexpr uint32_t kHighlightHex = 0x303030;

constexpr uint8_t kToneMix = 51;      // ca. 20 % pladsfarve i sektorens baggrund
constexpr uint8_t kToneMixDim = 31;   // sektorer, der ikke er valgt, når nogen er valgt
constexpr int kRingInner = 65;        // = mtg::kCenterZoneR
constexpr int kRingOuter = 180;
constexpr int kBorderWidth = 8;

inline lv_color_t seatColor(uint8_t seat) { return lv_color_hex(kSeatHex[seat & 3]); }
inline lv_color_t tone(lv_color_t c, uint8_t mix) { return lv_color_mix(c, lv_color_black(), mix); }

// Fontstørrelse efter antal spillere: 2 -> 110, 3 -> 90, 4 -> 72.
inline const lv_font_t* lifeFont(uint8_t players) {
  return players <= 2 ? &num_110 : players == 3 ? &num_90 : &num_72;
}

}  // namespace ui
