// Fælles hjælpere for visningerne i src/ui og apps-UI'erne i src/apps.
#pragma once
#include <lvgl.h>
#include <stdint.h>

#include "app.h"
#include "power.h"

namespace ui {

// Vinkler som i lib/core/geometry.h: 0 = bund (kl. 6), stigende med uret.
// Punkt i afstand r fra centrum.
lv_point_t polar(int16_t angleDeg, int r);

// Ring-sektor (lv_arc uden knop og indikator) med ydre radius rOuter og bredde width.
lv_obj_t* makeRingArc(lv_obj_t* parent, int rOuter, int width);
// Sætter sektorens udstrækning: centreret om centerDeg, span grader bred, gap grader luft i hver side.
void setRingSpan(lv_obj_t* arc, int16_t centerDeg, int16_t spanDeg, int16_t gapDeg);

// Gennemsigtig container uden stil, roteret om sit centrum og placeret med centrum i p.
lv_obj_t* makeBox(lv_obj_t* parent, int w, int h);
void placeBox(lv_obj_t* box, lv_point_t center, int16_t rotationDeg);

lv_obj_t* makeLabel(lv_obj_t* parent, const lv_font_t* font, lv_color_t color);

// Tal med typografisk minus (U+2212). withPlus: "+3" for positive.
void formatNumber(char* buf, size_t n, int v, bool withPlus);

// Listepunkt som i menuerne: tekst i Montserrat 24, valgt = hvid på grå, redigeres = orange kant.
lv_obj_t* makeListItem(lv_obj_t* parent);
void styleListItem(lv_obj_t* item, bool selected, bool editing);

inline void setHidden(lv_obj_t* o, bool hidden) {
  if (hidden) lv_obj_add_flag(o, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_remove_flag(o, LV_OBJ_FLAG_HIDDEN);
}

// Visningerne. build* kaldes én gang; update* når view-modellen er ændret.
void buildTable(lv_obj_t* scr);
void updateTable(const mtg::App& app, const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks);
void showTable(bool show);

void buildDetail(lv_obj_t* scr);
void updateDetail(const mtg::App& app);
void showDetail(bool show);

void buildList(lv_obj_t* scr);
void updateList(const mtg::App& app, const mtg::BatteryMonitor& bat);
void showList(bool show);

}  // namespace ui
