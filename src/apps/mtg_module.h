// MTG-livstælleren som modul. Logikken er v1's hovedløkke flyttet hertil uændret: App får hændelserne,
// og dens Effects udføres via værten. Eneste nye adfærd: Home i menuen fører til startskærmen.
#pragma once
#include "app.h"
#include "apps/module.h"

namespace apps {

class MtgModule final : public Module {
 public:
  void begin(Host& host, lv_obj_t* parent) override;
  void enter(uint32_t nowMs) override;
  void leave(uint32_t nowMs) override;
  void onGesture(const mtg::Gesture& g, uint32_t nowMs) override;
  void onEncoder(int16_t detents, uint32_t nowMs) override;
  void onTimer(uint32_t nowMs) override;
  void flush(uint32_t nowMs) override;
  bool save(uint32_t nowMs) override;
  mtg::PowerPolicy policy(uint32_t) const override { return mtg::kDefaultPolicy; }
  int16_t centerRadius() const override { return mtg::kCenterZoneR; }
  void render(const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks) override;

 private:
  void run(const mtg::Effects& fx);
  void shareSettings();

  Host* host_ = nullptr;
  mtg::App* app_ = nullptr;
};

}  // namespace apps
