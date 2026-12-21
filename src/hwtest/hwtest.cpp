// Verifikation af hardware-adapterne (opgave 11, step 3). Env "hwtest".
//
//   - Skærmen (LVGL) viser liv, encoder, touch og strøm.
//   - Drej: lysstyrke op/ned i trin på 10 %.
//   - Kort tryk: spiller næste af de 7 haptiske hændelser.
//   - Første opstart gemmer liv 37 i NVS. Efter genstart skal der stå "liv 37 (fra NVS)".
//   - Hold fingeren i 3 s: deep sleep. Drej eller tryk for at vække.
#include <Arduino.h>
#include <esp_sleep.h>
#include <lvgl.h>

#include "hw/hw.h"

namespace {

lv_obj_t* lblTitle;
lv_obj_t* lblInfo;
int brightness = 60;
int32_t encTotal = 0;
uint32_t pressStart = 0;
bool pressed = false;
uint8_t nextEvent = 0;
const char* lifeText = "?";
char lifeBuf[48];

const struct {
  mtg::HapticEvent e;
  const char* name;
} kEvents[] = {{mtg::HapticEvent::Tick, "Tick"},       {mtg::HapticEvent::Select, "Select"},
               {mtg::HapticEvent::Double, "Double"},   {mtg::HapticEvent::Bump, "Bump"},
               {mtg::HapticEvent::Confirm, "Confirm"}, {mtg::HapticEvent::Lethal, "Lethal"},
               {mtg::HapticEvent::Warn, "Warn"}};
const char* lastEvent = "-";

void testStore() {
  mtg::SavedData d;
  if (hw::storeLoad(d) && d.hasGame) {
    snprintf(lifeBuf, sizeof lifeBuf, "liv %d (fra NVS)", d.game.p[0].life);
    Serial.printf("[store] indlæst: liv %d\n", d.game.p[0].life);
  } else {
    d = mtg::defaultSaved();
    d.hasGame = true;
    d.game.p[0].life = 37;
    const bool ok = hw::storeSave(d);
    snprintf(lifeBuf, sizeof lifeBuf, "gemt liv 37: %s", ok ? "OK - genstart" : "FEJL");
    Serial.printf("[store] intet gemt; gemmer liv 37: %s\n", ok ? "OK" : "FEJL");
  }
  lifeText = lifeBuf;
}

void refresh() {
  const int8_t bat = hw::batteryPercent();
  lv_label_set_text_fmt(lblInfo,
                        "%s\nencoder %ld   lys %d %%\nhaptik: %s\nUSB %s   batteri %d %%",
                        lifeText, static_cast<long>(encTotal), brightness, lastEvent,
                        hw::usbPowered() ? "ja" : "nej", bat);
}

}  // namespace

void setup() {
  Serial.begin(115200);
  const uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 2000) delay(10);
  const bool fromDeepSleep = esp_sleep_get_wakeup_causes() & (1u << ESP_SLEEP_WAKEUP_EXT1);
  Serial.printf("\n=== hwtest === %s\n", fromDeepSleep ? "vækket fra deep sleep" : "normal opstart");

  hw::backlightBegin();
  const bool disp = hw::displayBegin();
  const bool touch = hw::touchBegin();
  const bool hap = hw::hapticsBegin();
  hw::encoderBegin();
  Serial.printf("[hw] skærm %s, touch %s, haptik %s\n", disp ? "OK" : "FEJL",
                touch ? "OK" : "FEJL", hap ? "OK" : "FEJL");

  lv_obj_t* scr = lv_screen_active();
  lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
  lblTitle = lv_label_create(scr);
  lv_obj_set_style_text_font(lblTitle, &lv_font_montserrat_24, 0);
  lv_obj_set_style_text_color(lblTitle, lv_color_hex(0xE69F00), 0);
  lv_label_set_text(lblTitle, fromDeepSleep ? "hwtest - vaekket" : "hwtest");
  lv_obj_align(lblTitle, LV_ALIGN_TOP_MID, 0, 50);
  lblInfo = lv_label_create(scr);
  lv_obj_set_style_text_color(lblInfo, lv_color_white(), 0);
  lv_obj_set_style_text_align(lblInfo, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(lblInfo, LV_ALIGN_CENTER, 0, 10);

  testStore();
  refresh();
  hw::backlightSet(brightness);
}

void loop() {
  static uint32_t lastRefresh = 0;
  const uint32_t now = millis();

  const int16_t d = hw::encoderTakeDetents();
  if (d != 0) {
    encTotal += d;
    brightness = constrain(brightness + 10 * d, 0, 100);
    hw::backlightSet(static_cast<uint8_t>(brightness));
    Serial.printf("[encoder] %+d -> lys %d %%\n", d, brightness);
    refresh();
  }

  int16_t x, y;
  const bool down = hw::touchRead(x, y);
  if (down && !pressed) {
    pressed = true;
    pressStart = now;
  } else if (down && pressed && now - pressStart >= 3000) {
    Serial.println("[sleep] deep sleep. Drej eller tryk for at vække.");
    Serial.flush();
    hw::deepSleepEnter();
  } else if (!down && pressed) {
    pressed = false;
    const auto& ev = kEvents[nextEvent];
    const uint32_t t = millis();
    hw::hapticsPlay(ev.e, true);
    while (hw::hapticsBusy() && millis() - t < 2000) delay(1);
    Serial.printf("[haptik] %s spillede i ca. %lu ms\n", ev.name,
                  static_cast<unsigned long>(millis() - t));
    lastEvent = ev.name;
    nextEvent = (nextEvent + 1) % (sizeof kEvents / sizeof kEvents[0]);
    refresh();
  }

  if (now - lastRefresh >= 2000) {
    lastRefresh = now;
    refresh();
  }
  lv_timer_handler();
  delay(5);
}
