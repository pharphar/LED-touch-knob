// Pomodoro som modul (spec pomodoro §4-§7). Egen blob i navnerum "pomo", nøgle "state".
#pragma once
#include "apps/module.h"
#include "pomodoro.h"

namespace apps {

class PomoModule final : public Module {
 public:
  void begin(Host& host, lv_obj_t* parent) override;
  void enter(uint32_t nowMs) override;
  void leave(uint32_t nowMs) override;
  void onGesture(const mtg::Gesture& g, uint32_t nowMs) override;
  void onEncoder(int16_t detents, uint32_t nowMs) override;
  void onTimer(uint32_t nowMs) override;
  void flush(uint32_t) override {}  // intet ventende: resttiden gemmes hvert minut og ved pause
  bool save(uint32_t nowMs) override;
  mtg::PowerPolicy policy(uint32_t nowMs) const override { return mtg::pomoPolicy(pomo_, nowMs); }
  int16_t centerRadius() const override { return kHoldRadius; }
  void render(const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks) override;

 private:
  static constexpr int16_t kHoldRadius = 110;  // hold på tallet åbner menuen (spec §5)

  void run(const mtg::PomoEffects& fx);
  void shareSettings();

  Host* host_ = nullptr;
  mtg::Pomodoro pomo_{mtg::defaultPomoConfig(), 0};
};

}  // namespace apps
