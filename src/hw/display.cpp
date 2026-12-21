#include <Arduino.h>
#include <esp_heap_caps.h>
#include <lvgl.h>

#include "board/pins.h"
#include "hw/hw.h"
#include "hw/lcd_qspi.h"

namespace hw {
namespace {

constexpr int kBufRows = 40;
lv_display_t* disp = nullptr;

void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  lcdBlit(a->x1, a->y1, a->x2, a->y2, reinterpret_cast<const uint16_t*>(px));
  lv_display_flush_ready(d);
}

// ST77916 skal have vinduer, der starter på lige og slutter på ulige koordinater.
void roundArea(lv_event_t* e) {
  lv_area_t* a = static_cast<lv_area_t*>(lv_event_get_param(e));
  a->x1 &= ~1;
  a->y1 &= ~1;
  a->x2 |= 1;
  a->y2 |= 1;
}

uint32_t tick() { return millis(); }

}  // namespace

bool displayBegin() {
  if (!lcdBegin()) return false;
  lv_init();
  lv_tick_set_cb(tick);
  disp = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
  const size_t bytes = static_cast<size_t>(LCD_WIDTH) * kBufRows * 2;
  void* b1 = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
  void* b2 = heap_caps_malloc(bytes, MALLOC_CAP_SPIRAM);
  if (!b1 || !b2) return false;
  lv_display_set_buffers(disp, b1, b2, bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
  lv_display_set_flush_cb(disp, flush);
  lv_display_add_event_cb(disp, roundArea, LV_EVENT_INVALIDATE_AREA, nullptr);
  return true;
}

void displayOff() { lcdDisplayOn(false); }
void displayOn() { lcdDisplayOn(true); }

}  // namespace hw
