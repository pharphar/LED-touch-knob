#include "apps/pomodoro/pomo_ui.h"

#include <stdio.h>
#include <string.h>

#include "apps/pomodoro/pomo_strings.h"
#include "ui/strings.h"
#include "ui/theme.h"
#include "ui/ui_internal.h"

namespace pomo_ui {
namespace {

using namespace ui;

constexpr uint32_t kPhaseHex[3] = {0xE69F00, 0x56B4E9, 0x009E73};  // Focus, Break, LongBreak
constexpr uint8_t kWaitingMix = 90;  // the full but dimmed ring while waiting
constexpr uint32_t kDotEmptyHex = 0x404040;

constexpr int kRingW = 8;
constexpr int kHoldROuter = 134;  // just outside the number (hold radius 110)
constexpr int kHoldW = 6;
constexpr int kDot = 12, kDotGap = 10;
constexpr int kMaxDots = mtg::kPomoMaxRounds;
constexpr int kItemCount = static_cast<int>(mtg::PomoItem::Close) + 1;
constexpr int kRows = 5;  // visible menu rows
constexpr int kRowH = 40;

// Offsets from the centre.
constexpr int kDotsY = -94, kNumberY = -12, kPhaseY = 58, kHintY = 92;
constexpr int kAlarmTextY = -42, kOvertimeY = 16, kAlarmHintY = 80;

// Everything the view depends on. Unchanged key = no update and no redraw.
struct ViewKey {
  mtg::PomoScreen screen;
  mtg::PomoState state;
  mtg::Phase phase;
  uint32_t seconds;  // shown time: remaining (rounded up), overtime in Alarm
  uint32_t periodMs;
  uint8_t roundDone;
  mtg::PomoConfig config;
  mtg::PomoItem menuItem;
  bool editing;
  uint8_t brightness;
  bool haptics;
  uint16_t completed;
  uint8_t holdTicks;
};

lv_obj_t* root;
lv_obj_t* timer;
lv_obj_t* track;
lv_obj_t* ring;
lv_obj_t* holdArc;
lv_obj_t* dots[kMaxDots];
lv_obj_t* number;
lv_obj_t* phaseLbl;
lv_obj_t* hint;
lv_obj_t* overtime;

lv_obj_t* menu;
lv_obj_t* title;
lv_obj_t* rows[kRows];
lv_obj_t* moreUp;
lv_obj_t* moreDown;

ViewKey lastKey;
bool haveKey = false;

lv_color_t phaseColor(mtg::Phase ph) { return lv_color_hex(kPhaseHex[static_cast<int>(ph) % 3]); }

const char* phaseWord(mtg::Phase ph) {
  switch (ph) {
    case mtg::Phase::Break: return str::kBreak;
    case mtg::Phase::LongBreak: return str::kLongBreak;
    default: return str::kFocus;
  }
}

const char* alarmText(mtg::Phase ph) {
  switch (ph) {
    case mtg::Phase::Break: return str::kBreakTime;
    case mtg::Phase::LongBreak: return str::kLongBreakTime;
    default: return str::kFocusTime;
  }
}

ViewKey makeKey(const mtg::Pomodoro& p, uint32_t nowMs, uint8_t holdTicks) {
  ViewKey k;
  memset(&k, 0, sizeof k);  // also clears padding, so memcmp is safe
  k.screen = p.screen();
  k.state = p.state();
  k.phase = p.phase();
  if (k.screen == mtg::PomoScreen::Timer) {  // the menu does not show the time
    k.seconds = p.state() == mtg::PomoState::Alarm ? p.overtimeMs(nowMs) / 1000 : (p.remainingMs(nowMs) + 999) / 1000;
    k.periodMs = p.periodMs();
  }
  k.roundDone = p.roundDone();
  k.config = p.config();
  k.menuItem = p.menuItem();
  k.editing = p.editing();
  k.brightness = p.brightnessStep();
  k.haptics = p.haptics();
  k.completed = p.completedCount();
  k.holdTicks = holdTicks;
  return k;
}

// Ring from 12 o'clock clockwise over the given share; it shrinks back towards 12 (counter-clockwise).
void setRingShare(lv_obj_t* arc, uint32_t part, uint32_t whole) {
  const uint32_t deg = whole == 0 ? 0 : static_cast<uint32_t>((static_cast<uint64_t>(part) * 360 + whole / 2) / whole);
  setHidden(arc, deg == 0);
  lv_arc_set_bg_angles(arc, 0, static_cast<lv_value_precise_t>(deg > 360 ? 360 : deg));
}

void buildTimer() {
  timer = makeBox(root, 2 * kRingOuter, 2 * kRingOuter);
  lv_obj_center(timer);

  track = makeRingArc(timer, kRingOuter, kRingW);
  lv_arc_set_bg_angles(track, 0, 360);
  ring = makeRingArc(timer, kRingOuter, kRingW);
  lv_arc_set_rotation(ring, 270);

  for (lv_obj_t*& d : dots) {
    d = makeBox(timer, kDot, kDot);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
  }
  number = makeLabel(timer, &num_110, lv_color_white());
  phaseLbl = makeLabel(timer, &lv_font_montserrat_24, lv_color_white());
  hint = makeLabel(timer, &lv_font_montserrat_20, lv_color_hex(kTextDimHex));
  overtime = makeLabel(timer, &num_72, lv_color_hex(kTextDimHex));

  holdArc = makeRingArc(timer, kHoldROuter, kHoldW);
  lv_arc_set_bg_angles(holdArc, 0, 360);
  lv_arc_set_rotation(holdArc, 270);
  lv_arc_set_range(holdArc, 0, 4);
  lv_obj_set_style_arc_opa(holdArc, LV_OPA_TRANSP, LV_PART_MAIN);
  lv_obj_set_style_arc_color(holdArc, lv_color_white(), LV_PART_INDICATOR);
  lv_obj_set_style_arc_opa(holdArc, LV_OPA_COVER, LV_PART_INDICATOR);
}

void buildMenu() {
  menu = makeBox(root, 2 * kRingOuter, 2 * kRingOuter);
  lv_obj_center(menu);
  title = makeLabel(menu, &lv_font_montserrat_20, lv_color_hex(kTextDimHex));
  lv_label_set_text(title, ui::str::kMenu);
  lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 34);
  for (lv_obj_t*& r : rows) r = makeListItem(menu);
  moreUp = makeLabel(menu, &lv_font_montserrat_14, lv_color_hex(kTextDimHex));
  lv_label_set_text(moreUp, LV_SYMBOL_UP);
  lv_obj_align(moreUp, LV_ALIGN_CENTER, 0, -(kRows + 1) * kRowH / 2 + 10);
  moreDown = makeLabel(menu, &lv_font_montserrat_14, lv_color_hex(kTextDimHex));
  lv_label_set_text(moreDown, LV_SYMBOL_DOWN);
  lv_obj_align(moreDown, LV_ALIGN_CENTER, 0, (kRows + 1) * kRowH / 2 - 10);
}

void updateTimer(const mtg::Pomodoro& p, const ViewKey& k) {
  const mtg::PomoState st = p.state();
  const bool alarm = st == mtg::PomoState::Alarm;
  const lv_color_t c = phaseColor(p.phase());

  // Edge ring: dim track, remaining time in the phase colour. Waiting: full and dimmed. Alarm: full.
  lv_obj_set_style_arc_color(track, tone(c, kToneMixDim), LV_PART_MAIN);
  lv_obj_set_style_arc_color(ring, st == mtg::PomoState::Waiting ? tone(c, kWaitingMix) : c, LV_PART_MAIN);
  if (st == mtg::PomoState::Running || st == mtg::PomoState::Paused)
    setRingShare(ring, k.seconds * 1000 > k.periodMs ? k.periodMs : k.seconds * 1000, k.periodMs);
  else
    setRingShare(ring, 1, 1);

  // Round dots: finished work periods in this round.
  const int n = p.config().rounds;
  for (int i = 0; i < kMaxDots; ++i) {
    setHidden(dots[i], i >= n);
    if (i >= n) continue;
    lv_obj_set_style_bg_color(dots[i], i < p.roundDone() ? phaseColor(mtg::Phase::Focus) : lv_color_hex(kDotEmptyHex), 0);
    lv_obj_align(dots[i], LV_ALIGN_CENTER, (2 * i - (n - 1)) * (kDot + kDotGap) / 2, kDotsY);
  }

  char buf[16];
  setHidden(number, alarm);
  setHidden(overtime, !alarm);
  if (alarm) {
    snprintf(buf, sizeof buf, "+%u:%02u", static_cast<unsigned>(k.seconds / 60), static_cast<unsigned>(k.seconds % 60));
    lv_label_set_text(overtime, buf);
    lv_obj_align(overtime, LV_ALIGN_CENTER, 0, kOvertimeY);
    lv_label_set_text(phaseLbl, alarmText(p.phase()));
    lv_obj_align(phaseLbl, LV_ALIGN_CENTER, 0, kAlarmTextY);
    lv_label_set_text(hint, str::kTapToStart);
    lv_obj_align(hint, LV_ALIGN_CENTER, 0, kAlarmHintY);
  } else {
    snprintf(buf, sizeof buf, "%u:%02u", static_cast<unsigned>(k.seconds / 60), static_cast<unsigned>(k.seconds % 60));
    lv_label_set_text(number, buf);
    lv_obj_set_style_text_color(number, st == mtg::PomoState::Paused ? lv_color_hex(kTextDimHex) : lv_color_white(), 0);
    lv_obj_align(number, LV_ALIGN_CENTER, 0, kNumberY);
    lv_label_set_text(phaseLbl, phaseWord(p.phase()));
    lv_obj_align(phaseLbl, LV_ALIGN_CENTER, 0, kPhaseY);
    const char* h = st == mtg::PomoState::Waiting ? str::kTapToStart : st == mtg::PomoState::Paused ? str::kPaused : nullptr;
    lv_label_set_text(hint, h ? h : "");
    lv_obj_align(hint, LV_ALIGN_CENTER, 0, kHintY);
  }
  setHidden(hint, !alarm && st == mtg::PomoState::Running);
  lv_obj_set_style_text_color(phaseLbl, c, 0);

  setHidden(holdArc, k.holdTicks == 0);
  lv_arc_set_value(holdArc, k.holdTicks);
}

void itemText(char* buf, size_t n, mtg::PomoItem item, const mtg::Pomodoro& p) {
  const mtg::PomoConfig& c = p.config();
  switch (item) {
    case mtg::PomoItem::Skip: snprintf(buf, n, "%s", str::kSkip); break;
    case mtg::PomoItem::Stop: snprintf(buf, n, "%s", str::kStop); break;
    case mtg::PomoItem::Focus: snprintf(buf, n, "%s  %u", str::kFocus, c.focusMin); break;
    case mtg::PomoItem::Break: snprintf(buf, n, "%s  %u", str::kBreak, c.breakMin); break;
    case mtg::PomoItem::LongBreak: snprintf(buf, n, "%s  %u", str::kLongBreak, c.longMin); break;
    case mtg::PomoItem::Rounds: snprintf(buf, n, "%s  %u", str::kRounds, c.rounds); break;
    case mtg::PomoItem::Alarm: snprintf(buf, n, "%s  %s", str::kAlarm, c.alarm ? ui::str::kOn : ui::str::kOff); break;
    case mtg::PomoItem::ResetCount: snprintf(buf, n, "%s  (%u)", str::kResetCount, p.completedCount()); break;
    case mtg::PomoItem::Brightness:
      snprintf(buf, n, "%s  %u/%u", ui::str::kBrightness, p.brightnessStep() + 1, mtg::kBrightnessSteps);
      break;
    case mtg::PomoItem::Haptics: snprintf(buf, n, "%s  %s", ui::str::kHaptics, p.haptics() ? ui::str::kOn : ui::str::kOff); break;
    case mtg::PomoItem::Home: snprintf(buf, n, "%s", ui::str::kHome); break;
    case mtg::PomoItem::Close: snprintf(buf, n, "%s", ui::str::kClose); break;
  }
}

// kRows rows around the selected item; the window stops at the ends of the list.
void updateMenu(const mtg::Pomodoro& p) {
  const int sel = static_cast<int>(p.menuItem());
  int first = sel - kRows / 2;
  if (first < 0) first = 0;
  if (first > kItemCount - kRows) first = kItemCount - kRows;
  char buf[32];
  for (int r = 0; r < kRows; ++r) {
    const int i = first + r;
    itemText(buf, sizeof buf, static_cast<mtg::PomoItem>(i), p);
    lv_label_set_text(rows[r], buf);
    styleListItem(rows[r], i == sel, i == sel && p.editing());
    lv_obj_align(rows[r], LV_ALIGN_CENTER, 0, (r - kRows / 2) * kRowH);
  }
  setHidden(moreUp, first == 0);
  setHidden(moreDown, first + kRows >= kItemCount);
}

}  // namespace

void begin(lv_obj_t* parent) {
  root = makeBox(parent, 2 * kRingOuter, 2 * kRingOuter);
  lv_obj_center(root);
  lv_obj_set_style_bg_color(root, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(root, LV_OPA_COVER, 0);
  buildTimer();
  buildMenu();
  haveKey = false;
  setHidden(root, true);
}

void show(bool visible) { setHidden(root, !visible); }

void render(const mtg::Pomodoro& p, uint32_t nowMs, uint8_t holdTicks) {
  const ViewKey k = makeKey(p, nowMs, holdTicks);
  if (haveKey && memcmp(&k, &lastKey, sizeof k) == 0) return;
  lastKey = k;
  haveKey = true;
  const bool isMenu = p.screen() == mtg::PomoScreen::Menu;
  setHidden(timer, isMenu);
  setHidden(menu, !isMenu);
  if (isMenu) updateMenu(p);
  else updateTimer(p, k);
}

}  // namespace pomo_ui
