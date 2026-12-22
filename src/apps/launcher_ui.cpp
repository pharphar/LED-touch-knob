#include "apps/launcher_ui.h"

#include "ui/strings.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"

namespace launcher_ui {
namespace {

using namespace ui;

struct AppInfo {
  const lv_image_dsc_t* icon;
  const char* name;
  uint32_t colorHex;
};

// Én linje pr. app, i AppId-rækkefølge.
const AppInfo kApps[mtg::kAppCount] = {
    {&icon_mtg, str::kAppMtg, kSeatHex[3]},
    {&icon_pomodoro, str::kAppPomodoro, kSeatHex[0]},
};

constexpr int kIconSize = 96;
constexpr int kIconY = -22;       // ikonets centrum i forhold til skærmens centrum
constexpr int kNeighbourDx = 168;  // nabo-ikoner står delvist uden for skærmen
constexpr uint8_t kNeighbourMix = 90;
constexpr int kDot = 10, kDotGap = 12;

lv_obj_t* root;
lv_obj_t* icons[mtg::kAppCount];
lv_obj_t* name;
lv_obj_t* dots[mtg::kAppCount];
int lastSelected = -1;

}  // namespace

void begin(lv_obj_t* parent) {
  root = makeBox(parent, 2 * kRingOuter, 2 * kRingOuter);
  lv_obj_center(root);
  lv_obj_set_style_bg_color(root, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
  for (uint8_t i = 0; i < mtg::kAppCount; ++i) {
    icons[i] = lv_image_create(root);
    lv_image_set_src(icons[i], kApps[i].icon);
    lv_obj_set_style_image_recolor_opa(icons[i], LV_OPA_COVER, 0);
    dots[i] = makeBox(root, kDot, kDot);
    lv_obj_set_style_radius(dots[i], LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dots[i], LV_OPA_COVER, 0);
    const int x = (2 * i - (mtg::kAppCount - 1)) * (kDot + kDotGap) / 2;
    lv_obj_align(dots[i], LV_ALIGN_BOTTOM_MID, x, -40);
  }
  name = makeLabel(root, &lv_font_montserrat_24, lv_color_white());
  lastSelected = -1;
  setHidden(root, true);
}

void show(bool visible) { setHidden(root, !visible); }

void render(const mtg::Launcher& launcher) {
  const int sel = static_cast<int>(launcher.selected());
  if (sel == lastSelected) return;
  lastSelected = sel;
  for (int i = 0; i < mtg::kAppCount; ++i) {
    const int offset = i - sel;
    setHidden(icons[i], offset < -1 || offset > 1);
    const lv_color_t c = lv_color_hex(kApps[i].colorHex);
    lv_obj_set_style_image_recolor(icons[i], offset == 0 ? c : tone(lv_color_hex(kTextDimHex), kNeighbourMix), 0);
    lv_obj_align(icons[i], LV_ALIGN_CENTER, offset * kNeighbourDx, kIconY);
    lv_obj_set_style_bg_color(dots[i], i == sel ? lv_color_white() : lv_color_hex(kHighlightHex), 0);
  }
  lv_label_set_text(name, kApps[sel].name);
  lv_obj_align(name, LV_ALIGN_CENTER, 0, kIconY + kIconSize / 2 + 26);
}

}  // namespace launcher_ui
