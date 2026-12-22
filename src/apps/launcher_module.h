// Startskærmen som modul (spec pomodoro §2): drej vælger app, tryk åbner den. Ingen menu, ingen blob.
#pragma once
#include "apps/module.h"
#include "launcher.h"

namespace apps {

class LauncherModule final : public Module {
 public:
  void begin(Host& host, lv_obj_t* parent) override;
  void enter(uint32_t nowMs) override;
  void leave(uint32_t nowMs) override;
  void onGesture(const mtg::Gesture& g, uint32_t nowMs) override;
  void onEncoder(int16_t detents, uint32_t nowMs) override;
  void onTimer(uint32_t) override {}
  void flush(uint32_t) override {}
  bool save(uint32_t) override { return true; }  // den sidst brugte app gemmes af værten i sys
  mtg::PowerPolicy policy(uint32_t) const override { return mtg::kDefaultPolicy; }
  int16_t centerRadius() const override { return mtg::kCenterZoneR; }
  void render(const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks) override;

 private:
  void run(const mtg::LauncherEffects& fx);

  Host* host_ = nullptr;
  mtg::Launcher launcher_{mtg::AppId::Mtg};
};

}  // namespace apps
