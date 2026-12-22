#include "ui/ui.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui/theme.h"
#include "ui/ui_internal.h"

namespace ui {

lv_point_t polar(int16_t angleDeg, int r) {
  const float a = angleDeg * 3.14159265f / 180.0f;
  return {static_cast<int32_t>(lroundf(kRingOuter - r * sinf(a))),
          static_cast<int32_t>(lroundf(kRingOuter + r * cosf(a)))};
}

lv_obj_t* makeRingArc(lv_obj_t* parent, int rOuter, int width) {
  lv_obj_t* arc = lv_arc_create(parent);
  lv_obj_remove_style_all(arc);
  lv_obj_remove_flag(arc, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(arc, 2 * rOuter, 2 * rOuter);
  lv_obj_center(arc);
  lv_obj_set_style_arc_width(arc, width, LV_PART_MAIN);
  lv_obj_set_style_arc_rounded(arc, false, LV_PART_MAIN);
  lv_obj_set_style_arc_opa(arc, LV_OPA_COVER, LV_PART_MAIN);
  lv_obj_set_style_arc_width(arc, width, LV_PART_INDICATOR);
  lv_obj_set_style_arc_rounded(arc, false, LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(arc, LV_OPA_TRANSP, LV_PART_INDICATOR);
  lv_arc_set_value(arc, 0);
  return arc;
}

void setRingSpan(lv_obj_t* arc, int16_t centerDeg, int16_t spanDeg, int16_t gapDeg) {
  if (spanDeg >= 360) {
    lv_arc_set_bg_angles(arc, 0, 360);
    return;
  }
  // LVGL: 0 grader = kl. 3, med uret. Vores 0 = kl. 6, så +90.
  const int start = ((centerDeg - spanDeg / 2 + gapDeg + 90) % 360 + 360) % 360;
  const int end = ((centerDeg + spanDeg / 2 - gapDeg + 90) % 360 + 360) % 360;
  lv_arc_set_bg_angles(arc, static_cast<lv_value_precise_t>(start), static_cast<lv_value_precise_t>(end));
}

lv_obj_t* makeBox(lv_obj_t* parent, int w, int h) {
  lv_obj_t* box = lv_obj_create(parent);
  lv_obj_remove_style_all(box);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(box, w, h);
  lv_obj_set_style_transform_pivot_x(box, w / 2, 0);
  lv_obj_set_style_transform_pivot_y(box, h / 2, 0);
  return box;
}

void placeBox(lv_obj_t* box, lv_point_t c, int16_t rotationDeg) {
  const int w = lv_obj_get_style_width(box, 0);
  const int h = lv_obj_get_style_height(box, 0);
  lv_obj_set_pos(box, c.x - w / 2, c.y - h / 2);
  lv_obj_set_style_transform_rotation(box, ((rotationDeg % 360) + 360) % 360 * 10, 0);
}

lv_obj_t* makeLabel(lv_obj_t* parent, const lv_font_t* font, lv_color_t color) {
  lv_obj_t* l = lv_label_create(parent);
  lv_obj_set_style_text_font(l, font, 0);
  lv_obj_set_style_text_color(l, color, 0);
  lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
  lv_label_set_text(l, "");
  return l;
}

void formatNumber(char* buf, size_t n, int v, bool withPlus) {
  if (v < 0) snprintf(buf, n, "\xE2\x88\x92%d", -v);
  else if (withPlus) snprintf(buf, n, "+%d", v);
  else snprintf(buf, n, "%d", v);
}

namespace {

// Alt, hvad visningen afhænger af. Uændret nøgle = ingen opdatering og ingen gentegning.
struct ViewKey {
  mtg::Screen screen;
  mtg::GameState game;
  int8_t selected;
  bool pendingHas;
  mtg::Target pendingTarget;
  int16_t pendingValue;
  uint8_t detailSeat, detailCounter;
  bool bootContinue;
  mtg::SetupStep setupStep;
  bool setupSame;
  mtg::GameConfig draft, last;
  mtg::MenuItem menuItem;
  bool adjustingBrightness;
  mtg::Settings settings;
  bool undoVisible;
  int8_t batPercent;
  bool batCharging;
  uint8_t holdTicks;
};

lv_obj_t* root;
ViewKey lastKey;
bool haveKey = false;
mtg::Screen shown = mtg::Screen::Boot;
bool anyShown = false;

ViewKey makeKey(const mtg::App& app, const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks) {
  ViewKey k;
  memset(&k, 0, sizeof k);  // nulstiller også padding, så memcmp er sikker
  k.screen = app.screen();
  k.game = app.game();
  k.selected = app.selectedSeat();
  k.pendingHas = app.pending().hasTarget();
  k.pendingTarget = app.pending().target();
  k.pendingValue = app.pending().value();
  k.detailSeat = app.detailSeat();
  k.detailCounter = app.detailCounter();
  k.bootContinue = app.bootContinueSelected();
  k.setupStep = app.setupStep();
  k.setupSame = app.setupSameSelected();
  k.draft = app.draftConfig();
  k.last = app.lastConfig();
  k.menuItem = app.menuItem();
  k.adjustingBrightness = app.adjustingBrightness();
  k.settings = app.settings();
  k.undoVisible = app.newGameUndoVisible(nowMs);
  k.batPercent = bat.percent();
  k.batCharging = bat.charging();
  k.holdTicks = holdTicks;
  return k;
}

}  // namespace

void styleScreen(lv_obj_t* scr) {
  lv_obj_remove_style_all(scr);
  lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_style_bg_color(scr, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
}

void begin(lv_obj_t* parent) {
  root = lv_obj_create(parent);
  lv_obj_remove_style_all(root);
  lv_obj_remove_flag(root, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_remove_flag(root, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(root, 2 * kRingOuter, 2 * kRingOuter);
  lv_obj_center(root);
  lv_obj_set_style_bg_color(root, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
  buildTable(root);
  buildDetail(root);
  buildList(root);
  showTable(false);
  showDetail(false);
  showList(false);
  haveKey = false;
  anyShown = false;
}

void show(bool visible) { setHidden(root, !visible); }

void render(const mtg::App& app, const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks) {
  const ViewKey k = makeKey(app, bat, nowMs, holdTicks);
  if (haveKey && memcmp(&k, &lastKey, sizeof k) == 0) return;
  lastKey = k;
  haveKey = true;

  const mtg::Screen s = app.screen();
  const bool isTable = s == mtg::Screen::Table;
  const bool isDetail = s == mtg::Screen::Detail;
  const bool isList = !isTable && !isDetail;
  if (!anyShown || s != shown) {
    showTable(isTable);
    showDetail(isDetail);
    showList(isList);
    shown = s;
    anyShown = true;
  }
  if (isTable) updateTable(app, bat, nowMs, holdTicks);
  else if (isDetail) updateDetail(app);
  else updateList(app, bat);
}

}  // namespace ui
