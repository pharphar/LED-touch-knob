#pragma once
#include <cstdint>

#include "haptic_map.h"
#include "platform.h"

namespace mtg {

struct LauncherEffects { HapticEvent haptic; bool hasHaptic = false; bool open = false; };

// Startskærmens karrusel: drej vælger app (ingen wrap), tryk åbner den.
class Launcher {
 public:
  explicit Launcher(AppId selected);
  LauncherEffects onEncoder(int16_t detents);  // klemt til [0, kAppCount-1]; Tick ved skift, Bump ved stop
  LauncherEffects onTap();                     // open = true, Select
  AppId selected() const;

 private:
  AppId selected_;
};

}  // namespace mtg
