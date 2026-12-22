#include "apps/pomodoro/pomo_module.h"

#include "apps/pomodoro/pomo_ui.h"
#include "hw/hw.h"
#include "pomo_persist.h"

namespace apps {

namespace {
constexpr const char* kNs = "pomo";
constexpr const char* kKey = "state";
}  // namespace

// Et ugyldigt eller manglende blob giver standardværdier. Efter strømsvigt står en kørende periode
// på pause med den sidst gemte resttid (fromSaved giver aldrig Running eller Alarm).
void PomoModule::begin(Host& host, lv_obj_t* parent) {
  host_ = &host;
  uint8_t buf[mtg::kEncodedMax];
  const size_t n = hw::blobLoad(kNs, kKey, buf, sizeof buf);
  mtg::PomoSaved saved;
  if (n > 0 && mtg::decodePomo(buf, n, saved)) pomo_ = mtg::Pomodoro::fromSaved(saved, 0);
  pomo_ui::begin(parent);
}

void PomoModule::enter(uint32_t) {
  const mtg::SysSettings& s = host_->sys();
  pomo_.setSys(s.brightnessStep, s.haptics);
  pomo_ui::show(true);
}

// Kører perioden, sættes den på pause og gemmes (spec §3).
void PomoModule::leave(uint32_t nowMs) {
  run(pomo_.leave(nowMs));
  pomo_ui::show(false);
}

// Lysstyrke og haptik i pomodoro-menuen er de fælles indstillinger.
void PomoModule::shareSettings() {
  mtg::SysSettings& s = host_->sys();
  s.brightnessStep = pomo_.brightnessStep();
  s.haptics = pomo_.haptics();
}

// Alarmen spiller uanset Haptics, og ikke sammen med en anden haptik i samme trin, som ville afbryde
// sekvensen. Skærmen vækkes først, så alarmen ses.
void PomoModule::run(const mtg::PomoEffects& fx) {
  shareSettings();
  if (fx.wake) host_->wake();
  if (fx.endPress) host_->endPress();
  if (fx.alarm) {
    host_->alarm();
  } else if (fx.hasHaptic) {
    host_->haptic(fx.haptic);
  }
  if (fx.saveDirty) host_->markDirty();
  if (fx.saveNow) host_->saveNow();
  if (fx.goHome) host_->goHome();
}

// Langt tryk uden for tallet stopper kun en alarm, der ringer (spec §5, §7).
void PomoModule::onGesture(const mtg::Gesture& g, uint32_t nowMs) {
  switch (g.type) {
    case mtg::GestureType::Tap: run(pomo_.onTap(nowMs)); break;
    case mtg::GestureType::HoldTick: run(pomo_.onHoldTick(nowMs)); break;
    case mtg::GestureType::CenterHold: run(pomo_.onCenterHold(nowMs)); break;
    case mtg::GestureType::LongPress: run(pomo_.onLongPress(nowMs)); break;
    case mtg::GestureType::None: break;
  }
}

void PomoModule::onEncoder(int16_t detents, uint32_t nowMs) { run(pomo_.onEncoder(detents, nowMs)); }

void PomoModule::onTimer(uint32_t nowMs) { run(pomo_.onTimer(nowMs)); }

bool PomoModule::save(uint32_t nowMs) {
  uint8_t buf[mtg::kPomoEncodedSize];
  const size_t n = mtg::encodePomo(pomo_.toSaved(nowMs), buf, sizeof buf);
  return n > 0 && hw::blobSave(kNs, kKey, buf, n);
}

void PomoModule::render(const mtg::BatteryMonitor&, uint32_t nowMs, uint8_t holdTicks) {
  pomo_ui::render(pomo_, nowMs, holdTicks);
}

}  // namespace apps
