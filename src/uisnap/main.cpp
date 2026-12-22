// Tegner UI'et på computeren og gemmer skærmbilleder som PPM (rund maske som på panelet).
// Bruges til at se visningerne uden boardet. Kør: .pio/build/uisnap/program OUTDIR
#include <lvgl.h>
#include <math.h>
#include <stdio.h>
#include <string>

#include "app.h"
#include "apps/launcher_ui.h"
#include "apps/pomodoro/pomo_ui.h"
#include "geometry.h"
#include "launcher.h"
#include "pomo_persist.h"
#include "pomodoro.h"
#include "power.h"
#include "ui/ui.h"

namespace {

constexpr int W = 360, H = 360;
uint16_t fb[W * H];
uint32_t fakeNow = 1000;
std::string outDir = ".";

uint32_t tick() { return fakeNow; }

void flush(lv_display_t* d, const lv_area_t* a, uint8_t* px) {
  const uint16_t* src = reinterpret_cast<const uint16_t*>(px);
  for (int y = a->y1; y <= a->y2; ++y)
    for (int x = a->x1; x <= a->x2; ++x) fb[y * W + x] = *src++;
  lv_display_flush_ready(d);
}

void save(const char* name) {
  const std::string path = outDir + "/" + name + ".ppm";
  FILE* f = fopen(path.c_str(), "wb");
  fprintf(f, "P6\n%d %d\n255\n", W, H);
  for (int y = 0; y < H; ++y) {
    for (int x = 0; x < W; ++x) {
      const float dx = x - 179.5f, dy = y - 179.5f;
      uint8_t rgb[3];
      if (dx * dx + dy * dy > 180.0f * 180.0f) {
        rgb[0] = rgb[1] = rgb[2] = 0x28;  // uden for det runde panel
      } else {
        const uint16_t c = fb[y * W + x];
        rgb[0] = static_cast<uint8_t>(((c >> 11) & 0x1F) * 255 / 31);
        rgb[1] = static_cast<uint8_t>(((c >> 5) & 0x3F) * 255 / 63);
        rgb[2] = static_cast<uint8_t>((c & 0x1F) * 255 / 31);
      }
      fwrite(rgb, 1, 3, f);
    }
  }
  fclose(f);
  printf("%s\n", path.c_str());
}

void shot(const mtg::App& app, const mtg::BatteryMonitor& bat, const char* name, uint8_t hold = 0) {
  ui::render(app, bat, fakeNow, hold);
  lv_refr_now(nullptr);
  save(name);
}

// Et punkt midt i sæde s's sektor.
void seatPoint(uint8_t s, uint8_t n, int16_t& x, int16_t& y, int r = 122) {
  const float a = mtg::seatAngleDeg(s, n) * 3.14159265f / 180.0f;
  x = static_cast<int16_t>(180 - r * sinf(a));
  y = static_cast<int16_t>(180 + r * cosf(a));
}

void tapSeat(mtg::App& app, uint8_t s) {
  int16_t x, y;
  seatPoint(s, app.game().config.players, x, y);
  app.onTap(x, y, fakeNow);
}

void commit(mtg::App& app) {
  fakeNow += 2100;
  app.onTimer(fakeNow);
}

// Detaljevisning for sæde s, vælg tæller idx og drej d.
void detailAdjust(mtg::App& app, uint8_t s, uint8_t idx, int16_t d) {
  const uint8_t n = app.game().config.players;
  int16_t x, y;
  seatPoint(s, n, x, y);
  app.onLongPress(x, y, fakeNow);
  const uint8_t cnt = app.detailCounterCount();
  const float a = (mtg::seatAngleDeg(s, n) + idx * 360 / cnt) * 3.14159265f / 180.0f;
  app.onTap(static_cast<int16_t>(180 - 122 * sinf(a)), static_cast<int16_t>(180 + 122 * cosf(a)), fakeNow);
  app.onEncoder(d, fakeNow);
}

void backToTable(mtg::App& app) { app.onTap(180, 180, fakeNow); }

void shotLauncher(const mtg::Launcher& l, const char* name) {
  launcher_ui::render(l);
  lv_refr_now(nullptr);
  save(name);
}

void shotPomo(const mtg::Pomodoro& p, const char* name, uint8_t hold = 0) {
  pomo_ui::render(p, fakeNow, hold);
  lv_refr_now(nullptr);
  save(name);
}

mtg::Pomodoro restored(mtg::Phase phase, mtg::PomoState state, uint32_t remainingMs, uint8_t roundDone) {
  mtg::PomoSaved s{mtg::defaultPomoConfig(), phase, state, remainingMs, roundDone, 6};
  return mtg::Pomodoro::fromSaved(s, fakeNow);
}

// Startskærm og pomodoro (spec pomodoro §2, §5, §7).
void pomodoroScenes() {
  ui::show(false);
  launcher_ui::show(true);
  mtg::Launcher launcher(mtg::AppId::Mtg);
  shotLauncher(launcher, "20_launcher_life");
  launcher.onEncoder(1);
  shotLauncher(launcher, "21_launcher_pomodoro");
  launcher_ui::show(false);

  pomo_ui::show(true);
  mtg::Pomodoro waiting(mtg::defaultPomoConfig(), fakeNow);
  shotPomo(waiting, "22_pomo_waiting");

  mtg::Pomodoro p = restored(mtg::Phase::Focus, mtg::PomoState::Waiting, 0, 2);
  p.onTap(fakeNow);
  fakeNow += 6 * 60000 + 17000;
  shotPomo(p, "23_pomo_running");
  shotPomo(p, "24_pomo_running_hold", 2);

  mtg::Pomodoro paused = restored(mtg::Phase::Break, mtg::PomoState::Paused, 3 * 60000 + 12000, 1);
  shotPomo(paused, "25_pomo_paused_break");

  // The last focus period of the round ends: next is the long break, all dots filled.
  mtg::Pomodoro alarm = restored(mtg::Phase::Focus, mtg::PomoState::Paused, 5000, 3);
  alarm.onTap(fakeNow);
  fakeNow += 5000;
  alarm.onTimer(fakeNow);
  fakeNow += 2 * 60000 + 15000;
  alarm.onTimer(fakeNow);
  shotPomo(alarm, "26_pomo_alarm_overtime");

  p.onCenterHold(fakeNow);
  p.onEncoder(5, fakeNow);
  shotPomo(p, "27_pomo_menu");
  p.onEncoder(-3, fakeNow);
  p.onTap(fakeNow);
  p.onEncoder(5, fakeNow);
  shotPomo(p, "28_pomo_menu_edit_focus");
  p.onTap(fakeNow);
  p.onEncoder(20, fakeNow);
  shotPomo(p, "29_pomo_menu_end");
}

}  // namespace

int main(int argc, char** argv) {
  if (argc > 1) outDir = argv[1];
  lv_init();
  lv_tick_set_cb(tick);
  lv_display_t* disp = lv_display_create(W, H);
  lv_display_set_color_format(disp, LV_COLOR_FORMAT_RGB565);
  static uint8_t buf[W * H * 2];
  lv_display_set_buffers(disp, buf, nullptr, sizeof buf, LV_DISPLAY_RENDER_MODE_FULL);
  lv_display_set_flush_cb(disp, flush);
  ui::styleScreen(lv_screen_active());
  ui::begin(lv_screen_active());
  ui::show(true);
  launcher_ui::begin(lv_screen_active());
  pomo_ui::begin(lv_screen_active());

  mtg::BatteryMonitor bat;
  mtg::BatteryMonitor usb;
  usb.update(-1, true);

  // Bord, 4 spillere Commander.
  mtg::SavedData sd = mtg::defaultSaved();
  mtg::App app(sd, fakeNow);
  app.startGameForTest(mtg::makeConfig(mtg::Format::Commander, 4), fakeNow);
  shot(app, bat, "01_table4_start");
  detailAdjust(app, 2, 0, 3);  // poison 3 på sæde 2
  commit(app);
  backToTable(app);
  detailAdjust(app, 3, 1, 15);  // 15 commander damage på sæde 3
  commit(app);
  backToTable(app);
  tapSeat(app, 1);
  app.onEncoder(-3, fakeNow);
  shot(app, usb, "02_table4_selected_pending");

  // Detaljevisning for sæde 3 med ventende commander damage.
  detailAdjust(app, 3, 2, 4);
  shot(app, usb, "03_detail4_seat3");
  commit(app);
  backToTable(app);

  // 2 spillere Standard; 3 spillere Custom med dødelig poison på sæde 0.
  mtg::App two(sd, fakeNow);
  two.startGameForTest(mtg::makeConfig(mtg::Format::Standard, 2), fakeNow);
  tapSeat(two, 0);
  two.onEncoder(5, fakeNow);
  shot(two, bat, "04_table2_pending");

  mtg::App three(sd, fakeNow);
  three.startGameForTest(mtg::makeConfig(mtg::Format::Custom, 3, 30), fakeNow);
  detailAdjust(three, 0, 0, 10);
  commit(three);
  shot(three, bat, "05_detail3_poison_lethal");
  backToTable(three);
  mtg::BatteryMonitor low;
  low.update(12, false);
  shot(three, low, "06_table3_lethal_lowbat");
  low.update(4, false);
  shot(three, low, "07_table3_charge_banner_hold", 2);

  // Menu.
  app.onCenterHold(fakeNow);
  app.onEncoder(3, fakeNow);
  shot(app, usb, "08_menu_brightness");

  // Opsætning og startskærm.
  mtg::App setup(sd, fakeNow);
  shot(setup, bat, "09_setup_same");
  setup.onEncoder(1, fakeNow);
  setup.onTap(180, 180, fakeNow);
  shot(setup, bat, "10_setup_format");
  setup.onTap(180, 180, fakeNow);
  shot(setup, bat, "11_setup_players");

  mtg::SavedData saved = mtg::defaultSaved();
  saved.hasGame = true;
  mtg::App boot(saved, fakeNow);
  shot(boot, bat, "12_boot");

  // Nyt spil: Undo i midten.
  boot.onTap(180, 180, fakeNow);
  boot.onCenterHold(fakeNow);
  boot.onEncoder(1, fakeNow);
  boot.onTap(180, 180, fakeNow);
  shot(boot, usb, "13_newgame_undo");

  pomodoroScenes();
  return 0;
}
