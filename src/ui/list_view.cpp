// Lister: startskærm, opsætning og menu. Drej for at vælge, tryk for at bekræfte (spec §5–§7).
// Vendt mod sæde 0 (bunden), dvs. uden rotation.
#include <stdio.h>

#include "ui/strings.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"

namespace ui {
namespace {

constexpr int kMaxItems = 7;
constexpr int kItemH = 38;
constexpr int kMenuItemH = 34;  // the menu's 7 items must fit between title and footer

lv_obj_t* page;
lv_obj_t* title;
lv_obj_t* subtitle;
lv_obj_t* items[kMaxItems];
lv_obj_t* bigValue;
lv_obj_t* hint;
lv_obj_t* footer;

const char* formatName(mtg::Format f) {
  switch (f) {
    case mtg::Format::Standard: return str::kStandard;
    case mtg::Format::Commander: return str::kCommander;
    default: return str::kCustom;
  }
}

// Viser count punkter centreret lodret; det valgte fremhæves.
void showItems(const char* const* texts, int count, int selected, int editing = -1, int itemH = kItemH) {
  const int top = -(count - 1) * itemH / 2;
  for (int i = 0; i < kMaxItems; ++i) {
    setHidden(items[i], i >= count);
    if (i >= count) continue;
    lv_label_set_text(items[i], texts[i]);
    styleListItem(items[i], i == selected, i == editing);
    lv_obj_align(items[i], LV_ALIGN_CENTER, 0, top + i * itemH);
  }
  setHidden(bigValue, true);
}

void showBigValue(int v) {
  for (lv_obj_t* it : items) setHidden(it, true);
  setHidden(bigValue, false);
  lv_label_set_text_fmt(bigValue, "%d", v);
  lv_obj_align(bigValue, LV_ALIGN_CENTER, 0, 0);
}

void setTitle(const char* t, const char* sub) {
  lv_label_set_text(title, t);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 48);
  lv_label_set_text(subtitle, sub ? sub : "");
  setHidden(subtitle, sub == nullptr);
  lv_obj_align_to(subtitle, title, LV_ALIGN_OUT_BOTTOM_MID, 0, 4);
}

void setHint(const char* h) {
  lv_label_set_text(hint, h ? h : "");
  setHidden(hint, h == nullptr);
  lv_obj_align(hint, LV_ALIGN_BOTTOM_MID, 0, -78);
}

void setFooter(const char* f) {
  lv_label_set_text(footer, f ? f : "");
  setHidden(footer, f == nullptr);
  lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, -46);
}

}  // namespace

lv_obj_t* makeListItem(lv_obj_t* parent) {
  lv_obj_t* it = makeLabel(parent, &lv_font_montserrat_24, lv_color_hex(kTextDimHex));
  lv_obj_set_style_bg_color(it, lv_color_hex(kHighlightHex), 0);
  lv_obj_set_style_radius(it, 10, 0);
  lv_obj_set_style_pad_hor(it, 14, 0);
  lv_obj_set_style_pad_ver(it, 3, 0);
  lv_obj_set_style_border_color(it, seatColor(0), 0);
  return it;
}

void styleListItem(lv_obj_t* l, bool selected, bool editing) {
  lv_obj_set_style_text_color(l, selected ? lv_color_white() : lv_color_hex(kTextDimHex), 0);
  lv_obj_set_style_bg_opa(l, selected ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(l, editing ? 2 : 0, 0);
}

void buildList(lv_obj_t* scr) {
  page = lv_obj_create(scr);
  lv_obj_remove_style_all(page);
  lv_obj_remove_flag(page, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_size(page, 2 * kRingOuter, 2 * kRingOuter);
  lv_obj_center(page);

  title = makeLabel(page, &lv_font_montserrat_20, lv_color_hex(kTextDimHex));
  subtitle = makeLabel(page, &lv_font_montserrat_14, lv_color_hex(kTextDimHex));
  for (lv_obj_t*& it : items) {
    it = makeListItem(page);
  }
  bigValue = makeLabel(page, &num_110, lv_color_white());
  hint = makeLabel(page, &lv_font_montserrat_14, lv_color_hex(kTextDimHex));
  footer = makeLabel(page, &lv_font_montserrat_14, lv_color_hex(kTextDimHex));
}

void showList(bool show) { setHidden(page, !show); }

void updateList(const mtg::App& app, const mtg::BatteryMonitor& bat) {
  static char sub[48];
  static char line[kMaxItems][32];
  const mtg::Screen s = app.screen();

  if (s == mtg::Screen::Boot) {
    const mtg::GameConfig& c = app.game().config;
    snprintf(sub, sizeof sub, "%s - %u %s", formatName(c.format), c.players, str::kPlayersSuffix);
    setTitle(str::kSavedGame, sub);
    const char* texts[] = {str::kContinue, str::kNewGame};
    showItems(texts, 2, app.bootContinueSelected() ? 0 : 1);
    setHint(nullptr);
    setFooter(nullptr);
    return;
  }

  if (s == mtg::Screen::Setup) {
    const mtg::GameConfig d = app.draftConfig();
    switch (app.setupStep()) {
      case mtg::SetupStep::SameAsLast: {
        const mtg::GameConfig& l = app.lastConfig();
        snprintf(sub, sizeof sub, "%s - %u %s - %u %s", formatName(l.format), l.players, str::kPlayersSuffix,
                 l.startLife, str::kLifeSuffix);
        setTitle(str::kNewGame, sub);
        const char* texts[] = {str::kSameAsLast, str::kChange};
        showItems(texts, 2, app.setupSameSelected() ? 0 : 1);
        break;
      }
      case mtg::SetupStep::Format: {
        setTitle(str::kFormat, nullptr);
        const char* texts[] = {str::kStandard, str::kCommander, str::kCustom};
        showItems(texts, 3, static_cast<int>(d.format));
        break;
      }
      case mtg::SetupStep::CustomLife:
        setTitle(str::kStartingLife, nullptr);
        showBigValue(d.startLife);
        break;
      case mtg::SetupStep::Players:
        setTitle(str::kPlayers, nullptr);
        showBigValue(d.players);
        break;
    }
    setHint(str::kTurnTapHint);
    setFooter(nullptr);
    return;
  }

  // Menu.
  const mtg::Settings& st = app.settings();
  snprintf(line[0], sizeof line[0], "%s", str::kUndo);
  snprintf(line[1], sizeof line[1], "%s", str::kNewGame);
  snprintf(line[2], sizeof line[2], "%s", str::kNewSetup);
  snprintf(line[3], sizeof line[3], "%s  %u/%u", str::kBrightness, st.brightnessStep + 1, mtg::kBrightnessSteps);
  snprintf(line[4], sizeof line[4], "%s  %s", str::kHaptics, st.haptics ? str::kOn : str::kOff);
  snprintf(line[5], sizeof line[5], "%s", str::kHome);
  snprintf(line[6], sizeof line[6], "%s", str::kClose);
  const char* texts[] = {line[0], line[1], line[2], line[3], line[4], line[5], line[6]};
  const int selected = static_cast<int>(app.menuItem());
  showItems(texts, 7, selected, app.adjustingBrightness() ? selected : -1, kMenuItemH);
  setTitle(str::kMenu, nullptr);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 34);
  setHint(nullptr);
  if (bat.percent() >= 0) snprintf(sub, sizeof sub, "%s %d%%%s", str::kBattery, bat.percent(), bat.charging() ? " " LV_SYMBOL_CHARGE : "");
  else snprintf(sub, sizeof sub, "%s --%s", str::kBattery, bat.charging() ? " " LV_SYMBOL_CHARGE : "");
  setFooter(sub);
  lv_obj_align(footer, LV_ALIGN_BOTTOM_MID, 0, -30);
}

}  // namespace ui
