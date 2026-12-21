// Detaljevisning: poison og commander damage for ét sæde, vendt mod spilleren (spec §4.2).
#include <stdio.h>

#include "geometry.h"
#include "ui/strings.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"

namespace ui {
namespace {

constexpr uint8_t kMaxCounters = mtg::kMaxPlayers;  // poison + op til 3 commanders
constexpr int kBoxW = 220, kBoxH = 140;

struct CounterW {
  lv_obj_t* bg;
  lv_obj_t* border;
  lv_obj_t* box;
  lv_obj_t* value;
  lv_obj_t* pending;
  lv_obj_t* icon;     // poison-dråbe
  lv_obj_t* caption;  // "poison" / "commander"
};

lv_obj_t* page;
CounterW counters[kMaxCounters];
lv_obj_t* centerBox;
lv_obj_t* lifeLbl;
lv_obj_t* lifeNote;

void buildCounter(CounterW& c) {
  c.bg = makeRingArc(page, kRingOuter, kRingOuter - kRingInner);
  c.border = makeRingArc(page, kRingOuter, kBorderWidth);
  c.box = makeBox(page, kBoxW, kBoxH);
  c.value = makeLabel(c.box, &num_72, lv_color_white());
  c.pending = makeLabel(c.box, &num_48, lv_color_white());
  c.icon = lv_image_create(c.box);
  lv_image_set_src(c.icon, &img_poison);
  lv_obj_set_style_image_recolor(c.icon, lv_color_white(), 0);
  lv_obj_set_style_image_recolor_opa(c.icon, LV_OPA_COVER, 0);
  c.caption = makeLabel(c.box, &lv_font_montserrat_14, lv_color_white());
}

}  // namespace

void buildDetail(lv_obj_t* scr) {
  page = lv_obj_create(scr);
  lv_obj_remove_style_all(page);
  lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(page, 2 * kRingOuter, 2 * kRingOuter);
  lv_obj_center(page);
  for (CounterW& c : counters) buildCounter(c);

  centerBox = makeBox(page, 2 * kRingInner, 2 * kRingInner);
  lifeLbl = makeLabel(centerBox, &num_48, lv_color_white());
  lifeNote = makeLabel(centerBox, &lv_font_montserrat_20, lv_color_white());
}

void showDetail(bool show) { setHidden(page, !show); }

void updateDetail(const mtg::App& app) {
  const mtg::GameState& g = app.game();
  const uint8_t seat = app.detailSeat();
  const uint8_t n = app.detailCounterCount();
  const int16_t offset = mtg::seatAngleDeg(seat, g.config.players);
  const mtg::Pending& pend = app.pending();
  char buf[16];

  for (uint8_t i = 0; i < kMaxCounters; ++i) {
    CounterW& c = counters[i];
    const bool used = i < n;
    setHidden(c.bg, !used);
    setHidden(c.box, !used);
    setHidden(c.border, !used || app.detailCounter() != i);
    if (!used) continue;

    const mtg::Target t = app.detailTarget(i);
    const bool poison = t.kind == mtg::CounterKind::Poison;
    const lv_color_t color = poison ? lv_color_hex(kPoisonHex) : seatColor(t.source);
    const int16_t value = mtg::counterValue(g, t);
    const bool lethal = poison ? value >= mtg::kPoisonLethal : value >= mtg::kCmdLethal;

    const int16_t ang = static_cast<int16_t>(offset + i * 360 / n);
    const int16_t span = static_cast<int16_t>(360 / n);
    setRingSpan(c.bg, ang, span, n > 1 ? 1 : 0);
    setRingSpan(c.border, ang, span, n > 1 ? 1 : 0);
    lv_obj_set_style_arc_color(c.bg, lethal ? lv_color_hex(kLethalHex) : tone(color, kToneMix), LV_PART_MAIN);
    lv_obj_set_style_arc_color(c.border, color, LV_PART_MAIN);

    formatNumber(buf, sizeof buf, value, false);
    lv_label_set_text(c.value, buf);

    const bool hasPending = pend.hasTarget() && pend.target().kind == t.kind && pend.target().player == t.player &&
                            pend.target().source == t.source && pend.value() != 0;
    setHidden(c.pending, !hasPending);
    int shift = 0;
    if (hasPending) {
      formatNumber(buf, sizeof buf, pend.value(), true);
      lv_label_set_text(c.pending, buf);
      lv_obj_set_style_text_color(c.pending, color, 0);
      lv_obj_update_layout(c.pending);
      shift = (lv_obj_get_width(c.pending) + 4) / 2;
    }
    lv_obj_align(c.value, LV_ALIGN_CENTER, -shift, -4);
    if (hasPending) lv_obj_align_to(c.pending, c.value, LV_ALIGN_OUT_RIGHT_BOTTOM, 4, -4);

    setHidden(c.icon, !poison);
    lv_label_set_text(c.caption, poison ? str::kPoison : str::kCommanderLower);
    if (poison) {
      lv_obj_align_to(c.icon, c.value, LV_ALIGN_OUT_BOTTOM_MID, -36, -2);
      lv_obj_align_to(c.caption, c.icon, LV_ALIGN_OUT_RIGHT_MID, 6, 0);
    } else {
      lv_obj_align_to(c.caption, c.value, LV_ALIGN_OUT_BOTTOM_MID, 0, -2);
    }

    // Alle tællere vender mod spilleren i detaljevisningen.
    placeBox(c.box, polar(ang, n == 1 ? 122 : 120), offset);
  }

  // Midten: spillerens liv. Commander damage trækker først fra livet, når ændringen lægges sammen.
  formatNumber(buf, sizeof buf, g.p[seat].life, false);
  lv_label_set_text(lifeLbl, buf);
  lv_obj_align(lifeLbl, LV_ALIGN_CENTER, 0, 4);
  lv_label_set_text(lifeNote, mtg::isLethal(g, seat) ? LV_SYMBOL_WARNING : "");
  lv_obj_align_to(lifeNote, lifeLbl, LV_ALIGN_OUT_TOP_MID, 0, 2);
  placeBox(centerBox, {kRingOuter, kRingOuter}, offset);
}

}  // namespace ui
