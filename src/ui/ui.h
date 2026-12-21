// LVGL-visninger (opgave 12). Objekterne bygges én gang i begin(); render() opdaterer dem
// kun, når noget i view-modellen har ændret sig, så et kald pr. loop er billigt.
#pragma once
#include <stdint.h>

#include "app.h"
#include "power.h"

namespace ui {

void begin();
void render(const mtg::App& app, const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks);

}  // namespace ui
