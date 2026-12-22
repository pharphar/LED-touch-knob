// Startskærmens UI (spec pomodoro §2): karrusel med ét stort ikon i midten, navnet under,
// dæmpede nabo-ikoner i kanterne og prikker nederst.
#pragma once
#include <lvgl.h>

#include "launcher.h"

namespace launcher_ui {

// Bygger UI'et i en rodcontainer i fuld skærmstørrelse under parent (skjult fra start).
void begin(lv_obj_t* parent);
void show(bool visible);
// Opdaterer kun, når det valgte app er ændret.
void render(const mtg::Launcher& launcher);

}  // namespace launcher_ui
