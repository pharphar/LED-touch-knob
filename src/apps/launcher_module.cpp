#include "apps/launcher_module.h"

#include "apps/launcher_ui.h"

namespace apps {

void LauncherModule::begin(Host& host, lv_obj_t* parent) {
  host_ = &host;
  launcher_ = mtg::Launcher(host.sys().lastApp);
  launcher_ui::begin(parent);
}

void LauncherModule::enter(uint32_t) { launcher_ui::show(true); }

void LauncherModule::leave(uint32_t) { launcher_ui::show(false); }

void LauncherModule::run(const mtg::LauncherEffects& fx) {
  if (fx.hasHaptic) host_->haptic(fx.haptic);
  if (fx.open) host_->open(launcher_.selected());
}

// Tryk et vilkårligt sted åbner; langt tryk og hold på midten gør ingenting.
void LauncherModule::onGesture(const mtg::Gesture& g, uint32_t) {
  if (g.type == mtg::GestureType::Tap) run(launcher_.onTap());
}

void LauncherModule::onEncoder(int16_t detents, uint32_t) { run(launcher_.onEncoder(detents)); }

void LauncherModule::render(const mtg::BatteryMonitor&, uint32_t, uint8_t) { launcher_ui::render(launcher_); }

}  // namespace apps
