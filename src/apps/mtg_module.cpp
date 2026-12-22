#include "apps/mtg_module.h"

#include "hw/hw.h"
#include "ui/ui.h"

namespace apps {

void MtgModule::begin(Host& host, lv_obj_t* parent) {
  host_ = &host;
  mtg::SavedData saved;
  if (!hw::storeLoad(saved)) saved = mtg::defaultSaved();
  app_ = new mtg::App(saved, 0);  // App bruger ikke tiden i konstruktøren
  ui::begin(parent);
  ui::show(false);
}

void MtgModule::enter(uint32_t) {
  const mtg::SysSettings& s = host_->sys();
  app_->setSettings(mtg::Settings{s.brightnessStep, s.haptics});
  ui::show(true);
}

// Home har allerede lagt sammen og gemt; flush her dækker alle andre veje ud af appen.
void MtgModule::leave(uint32_t nowMs) {
  run(app_->flush(nowMs));
  ui::show(false);
}

// Lysstyrke og haptik ændres i MTG-menuen: de er fælles og skrives til sys (værten gemmer ved ændring).
void MtgModule::shareSettings() {
  mtg::SysSettings& s = host_->sys();
  s.brightnessStep = app_->settings().brightnessStep;
  s.haptics = app_->settings().haptics;
}

// Udfører en Effects: kun den vigtigste haptiske hændelse (kontrakten i app.h), gemning og Home.
// Indstillingerne deles først, så et skift af Haptics gælder for sin egen bekræftelse (som i v1).
void MtgModule::run(const mtg::Effects& fx) {
  shareSettings();
  if (fx.hapticCount > 0) host_->haptic(fx.haptics[0]);
  if (fx.saveDirty) host_->markDirty();
  if (fx.saveNow) host_->saveNow();
  if (fx.goHome) host_->goHome();
}

void MtgModule::onGesture(const mtg::Gesture& g, uint32_t nowMs) {
  switch (g.type) {
    case mtg::GestureType::Tap: run(app_->onTap(g.x, g.y, nowMs)); break;
    case mtg::GestureType::LongPress: run(app_->onLongPress(g.x, g.y, nowMs)); break;
    case mtg::GestureType::HoldTick: run(app_->onHoldTick(nowMs)); break;
    case mtg::GestureType::CenterHold: run(app_->onCenterHold(nowMs)); break;
    case mtg::GestureType::None: break;
  }
}

void MtgModule::onEncoder(int16_t detents, uint32_t nowMs) { run(app_->onEncoder(detents, nowMs)); }

void MtgModule::onTimer(uint32_t nowMs) { run(app_->onTimer(nowMs)); }

void MtgModule::flush(uint32_t nowMs) { run(app_->flush(nowMs)); }

bool MtgModule::save(uint32_t) { return hw::storeSave(app_->toSaved()); }

void MtgModule::render(const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks) {
  ui::render(*app_, bat, nowMs, holdTicks);
}

}  // namespace apps
