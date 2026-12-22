// LVGL-visninger (opgave 12). Objekterne bygges én gang i begin(); render() opdaterer dem
// kun, når noget i view-modellen har ændret sig, så et kald pr. loop er billigt.
#pragma once
#include <lvgl.h>
#include <stdint.h>

#include "app.h"
#include "power.h"

namespace ui {

// Gør den aktive skærm sort og ikke-scrollbar. Kaldes én gang, før app-UI'erne bygges.
void styleScreen(lv_obj_t* scr);

// Bygger MTG-UI'et i en rodcontainer i fuld skærmstørrelse under parent.
void begin(lv_obj_t* parent);
// Viser eller skjuler hele MTG-UI'et.
void show(bool visible);
void render(const mtg::App& app, const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks);

}  // namespace ui
