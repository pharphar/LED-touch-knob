#include "launcher.h"

namespace mtg {

Launcher::Launcher(AppId selected) : selected_(selected) {}

LauncherEffects Launcher::onEncoder(int16_t detents) {
  LauncherEffects fx{};
  if (detents == 0) return fx;
  int next = static_cast<int>(selected_) + detents;
  if (next < 0) next = 0;
  if (next > kAppCount - 1) next = kAppCount - 1;
  const AppId app = static_cast<AppId>(next);
  fx.haptic = app == selected_ ? HapticEvent::Bump : HapticEvent::Tick;
  fx.hasHaptic = true;
  selected_ = app;
  return fx;
}

LauncherEffects Launcher::onTap() {
  LauncherEffects fx{};
  fx.haptic = HapticEvent::Select;
  fx.hasHaptic = true;
  fx.open = true;
  return fx;
}

AppId Launcher::selected() const { return selected_; }

}  // namespace mtg
