// Pomodoro UI (spec pomodoro §5, §7): timer with ring, phase, round dots and the hold ring, and
// the menu. Objects are built once in begin(); render() only touches them when the view changed.
#pragma once
#include <lvgl.h>
#include <stdint.h>

#include "pomodoro.h"

namespace pomo_ui {

// Builds the UI in a full-screen root container under parent (hidden at first).
void begin(lv_obj_t* parent);
void show(bool visible);
// holdTicks: progress of a hold on the number (0..4), drawn as a ring around it.
void render(const mtg::Pomodoro& p, uint32_t nowMs, uint8_t holdTicks);

}  // namespace pomo_ui
