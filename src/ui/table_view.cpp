// Bordvisning: én sektor pr. spiller, vendt mod spilleren, og midterzonen (spec §3, §4.1, §6).
#include <stdio.h>

#include "geometry.h"
#include "ui/strings.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"

namespace ui {
namespace {

constexpr int kBoxW = 240, kBoxH = 150;

struct SeatW {
  lv_obj_t* bg;      // sektorens baggrund
  lv_obj_t* border;  // kant i fuld farve på det valgte sæde
  lv_obj_t* box;     // roteret indhold
  lv_obj_t* life;
  lv_obj_t* pending;
  lv_obj_t* poisonRow;
  lv_obj_t* poisonVal;
  lv_obj_t* warn;    // commander damage >= 15
};

lv_obj_t* page;
SeatW seats[mtg::kMaxPlayers];

// Midterzonen.
lv_obj_t* center;
lv_obj_t* formatLbl;
lv_obj_t* batArc;
lv_obj_t* chargeSym;
lv_obj_t* chargeBanner;
lv_obj_t* undoLbl;
lv_obj_t* holdArc;

const char* formatName(mtg::Format f) {
  switch (f) {
    case mtg::Format::Standard: return str::kStandard;
    case mtg::Format::Commander: return str::kCommander;
    default: return str::kCustom;
  }
}

void buildSeat(SeatW& s, uint8_t i) {
  s.bg = makeRingArc(page, kRingOuter, kRingOuter - kRingInner);
  s.border = makeRingArc(page, kRingOuter, kBorderWidth);
  lv_obj_set_style_arc_color(s.border, seatColor(i), LV_PART_MAIN);

  s.box = makeBox(page, kBoxW, kBoxH);
  s.life = makeLabel(s.box, &num_72, lv_color_white());
  s.pending = makeLabel(s.box, &num_48, seatColor(i));

  // Poison: ikon + tal på én række under livet.
  s.poisonRow = lv_obj_create(s.box);
  lv_obj_remove_style_all(s.poisonRow);
  lv_obj_set_size(s.poisonRow, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(s.poisonRow, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(s.poisonRow, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_column(s.poisonRow, 4, 0);
  lv_obj_t* icon = lv_image_create(s.poisonRow);
  lv_image_set_src(icon, &img_poison);
  lv_obj_set_style_image_recolor(icon, lv_color_white(), 0);
  lv_obj_set_style_image_recolor_opa(icon, LV_OPA_COVER, 0);
  s.poisonVal = makeLabel(s.poisonRow, &lv_font_montserrat_24, lv_color_white());

  s.warn = makeLabel(s.box, &lv_font_montserrat_24, lv_color_white());
  lv_label_set_text(s.warn, LV_SYMBOL_WARNING);
}

void buildCenter() {
  center = lv_obj_create(page);
  lv_obj_remove_style_all(center);
  lv_obj_remove_flag(center, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_size(center, 2 * kRingInner, 2 * kRingInner);
  lv_obj_center(center);
  lv_obj_set_style_radius(center, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(center, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(center, LV_OPA_COVER, 0);

  formatLbl = makeLabel(center, &lv_font_montserrat_14, lv_color_hex(kTextDimHex));
  lv_obj_align(formatLbl, LV_ALIGN_CENTER, 0, 0);

  batArc = makeRingArc(center, kRingInner - 6, 4);
  lv_arc_set_bg_angles(batArc, 0, 360);
  lv_arc_set_rotation(batArc, 270);  // start kl. 12
  lv_arc_set_range(batArc, 0, 100);
  lv_obj_set_style_arc_color(batArc, lv_color_hex(0x404040), LV_PART_MAIN);
  lv_obj_set_style_arc_opa(batArc, LV_OPA_COVER, LV_PART_INDICATOR);

  chargeSym = makeLabel(center, &lv_font_montserrat_20, lv_color_white());
  lv_label_set_text(chargeSym, LV_SYMBOL_CHARGE);
  lv_obj_align(chargeSym, LV_ALIGN_CENTER, 0, -38);

  chargeBanner = makeLabel(center, &lv_font_montserrat_20, lv_color_white());
  lv_label_set_text(chargeBanner, str::kCharge);
  lv_obj_align(chargeBanner, LV_ALIGN_CENTER, 0, 26);

  undoLbl = makeLabel(center, &lv_font_montserrat_24, lv_color_white());
  lv_label_set_text(undoLbl, str::kUndo);
  lv_obj_set_style_bg_color(undoLbl, lv_color_hex(kHighlightHex), 0);
  lv_obj_set_style_bg_opa(undoLbl, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(undoLbl, 8, 0);
  lv_obj_set_style_pad_hor(undoLbl, 10, 0);
  lv_obj_set_style_pad_ver(undoLbl, 4, 0);
  lv_obj_align(undoLbl, LV_ALIGN_CENTER, 0, 0);

  holdArc = makeRingArc(center, kRingInner - 2, 6);
  lv_arc_set_bg_angles(holdArc, 0, 360);
  lv_arc_set_rotation(holdArc, 270);
  lv_arc_set_range(holdArc, 0, 4);
  lv_obj_set_style_arc_opa(holdArc, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_color(holdArc, lv_color_white(), LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(holdArc, LV_OPA_COVER, LV_PART_INDICATOR);
}

void layoutSeatBox(SeatW& s, const lv_font_t* font, bool hasPending, bool hasPoison, bool hasWarn) {
  lv_obj_set_style_text_font(s.life, font, 0);
  // Ventende ændring ved siden af livet; gruppen centreres. Poison og advarsel under (mod kanten).
  int shift = 0;
  if (hasPending) {
    lv_obj_update_layout(s.pending);
    shift = (lv_obj_get_width(s.pending) + 4) / 2;
  }
  lv_obj_align(s.life, LV_ALIGN_CENTER, -shift, -6);
  lv_obj_align_to(s.pending, s.life, LV_ALIGN_OUT_RIGHT_BOTTOM, 4, -4);
  setHidden(s.pending, !hasPending);
  lv_obj_align_to(s.poisonRow, s.life, LV_ALIGN_OUT_BOTTOM_MID, hasWarn ? -18 : 0, -4);
  setHidden(s.poisonRow, !hasPoison);
  if (hasPoison) {
    lv_obj_align_to(s.warn, s.poisonRow, LV_ALIGN_OUT_RIGHT_MID, 8, 0);
  } else {
    lv_obj_align_to(s.warn, s.life, LV_ALIGN_OUT_BOTTOM_MID, 0, -4);
  }
  setHidden(s.warn, !hasWarn);
}

}  // namespace

void buildTable(lv_obj_t* scr) {
  page = lv_obj_create(scr);
  lv_obj_remove_style_all(page);
  lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(page, 2 * kRingOuter, 2 * kRingOuter);
  lv_obj_center(page);
  for (uint8_t i = 0; i < mtg::kMaxPlayers; ++i) buildSeat(seats[i], i);
  buildCenter();
}

void showTable(bool show) { setHidden(page, !show); }

void updateTable(const mtg::App& app, const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks) {
  const mtg::GameState& g = app.game();
  const uint8_t n = g.config.players;
  const int8_t sel = app.selectedSeat();
  const mtg::Pending& pend = app.pending();
  const lv_font_t* font = lifeFont(n);
  char buf[16];

  for (uint8_t i = 0; i < mtg::kMaxPlayers; ++i) {
    SeatW& s = seats[i];
    const bool used = i < n;
    setHidden(s.bg, !used);
    setHidden(s.box, !used);
    setHidden(s.border, !used || sel != i);
    if (!used) continue;

    const int16_t ang = mtg::seatAngleDeg(i, n);
    const int16_t span = static_cast<int16_t>(360 / n);
    setRingSpan(s.bg, ang, span, 1);
    setRingSpan(s.border, ang, span, 1);

    const bool lethal = mtg::isLethal(g, i);
    const lv_color_t bg = lethal ? lv_color_hex(kLethalHex)
                                 : tone(seatColor(i), (sel >= 0 && sel != i) ? kToneMixDim : kToneMix);
    lv_obj_set_style_arc_color(s.bg, bg, LV_PART_MAIN);

    formatNumber(buf, sizeof buf, g.p[i].life, false);
    lv_label_set_text(s.life, buf);
    const bool hasPending = pend.hasTarget() && pend.target().kind == mtg::CounterKind::Life &&
                            pend.target().player == i && pend.value() != 0;
    if (hasPending) {
      formatNumber(buf, sizeof buf, pend.value(), true);
      lv_label_set_text(s.pending, buf);
    }
    const bool hasPoison = g.p[i].poison > 0;
    if (hasPoison) lv_label_set_text_fmt(s.poisonVal, "%u", g.p[i].poison);
    layoutSeatBox(s, font, hasPending, hasPoison, mtg::cmdWarning(g, i));

    // Indholdet ligger midt i ringen ved 2-3 spillere og lidt længere ude ved 4.
    const int r = n >= 4 ? 118 : 122;
    placeBox(s.box, polar(ang, r), ang);
  }

  // Midterzonen.
  lv_label_set_text(formatLbl, formatName(g.config.format));
  const bool undo = app.newGameUndoVisible(nowMs);
  setHidden(undoLbl, !undo);
  setHidden(formatLbl, undo);
  setHidden(batArc, !bat.showArc());
  if (bat.showArc()) {
    lv_arc_set_value(batArc, bat.percent());
    lv_obj_set_style_arc_color(batArc, bat.arcRed() ? lv_color_hex(kBatteryLowHex) : lv_color_white(),
                               LV_PART_INDICATOR);
  }
  setHidden(chargeSym, !bat.charging());
  setHidden(chargeBanner, !bat.showChargeBanner());
  setHidden(holdArc, holdTicks == 0);
  lv_arc_set_value(holdArc, holdTicks);
}

}  // namespace ui
