// Værten og app-modulerne (spec pomodoro §2, §3). Værten (main.cpp) ejer input, strøm, lys, gemning
// pr. modul og de fælles indstillinger; et modul ejer sin kerne-logik, sit UI og sin egen blob.
#pragma once
#include <lvgl.h>
#include <stdint.h>

#include "haptic_map.h"
#include "input.h"
#include "platform.h"
#include "power.h"

namespace apps {

struct Host {
  virtual void haptic(mtg::HapticEvent e) = 0;  // respekterer sys.haptics
  virtual void alarm() = 0;                     // ignorerer sys.haptics (spec §7)
  virtual void markDirty() = 0;                 // det aktive moduls blob, højst hvert 5. s
  virtual void saveNow() = 0;                   // det aktive moduls blob, uden om tidsgrænsen
  virtual void wake() = 0;                      // tænd skærmen som input, men uden at forbruge input
  virtual void endPress() = 0;                  // resten af det igangværende tryk ignoreres
  virtual void goHome() = 0;                    // udføres efter den aktuelle hændelse
  virtual void open(mtg::AppId app) = 0;        // udføres efter den aktuelle hændelse
  virtual mtg::SysSettings& sys() = 0;          // lysstyrke og haptik; værten gemmer ved ændring
  virtual ~Host() = default;
};

class Module {
 public:
  virtual void begin(Host& host, lv_obj_t* parent) = 0;  // indlæs egen tilstand, byg UI skjult
  virtual void enter(uint32_t nowMs) = 0;                // vis; overtag sys
  virtual void leave(uint32_t nowMs) = 0;                // læg sammen og bed om gemning; skjul
  virtual void onGesture(const mtg::Gesture& g, uint32_t nowMs) = 0;
  virtual void onEncoder(int16_t detents, uint32_t nowMs) = 0;
  virtual void onTimer(uint32_t nowMs) = 0;
  virtual void flush(uint32_t nowMs) = 0;  // før dæmpning og dyb dvale
  virtual bool save(uint32_t nowMs) = 0;   // skriv egen blob nu; true = gemt (eller intet at gemme)
  virtual mtg::PowerPolicy policy(uint32_t nowMs) const = 0;
  virtual int16_t centerRadius() const = 0;
  virtual void render(const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks) = 0;
  virtual ~Module() = default;
};

}  // namespace apps
