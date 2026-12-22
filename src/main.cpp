// MTG-livstæller v1: hovedløkken (opgave 13). Al beslutningslogik ligger i lib/core;
// her læses input, App får hændelserne, og Effects udføres på hardwaren.
#include <Arduino.h>
#include <lvgl.h>

#include "app.h"
#include "input.h"
#include "persist.h"
#include "power.h"
#include "hw/hw.h"
#include "ui/ui.h"

namespace {

constexpr uint32_t kBatteryPeriodMs = 10000;
constexpr uint32_t kUsbPeriodMs = 1000;
constexpr uint32_t kSlowFrameMs = 40;  // skrives på seriel, så tegnetiden kan måles på boardet

mtg::App* app = nullptr;
mtg::PowerManager* power = nullptr;
mtg::GestureDetector gestures;
mtg::BatteryMonitor bat;
mtg::SaveThrottle throttle;

bool wasPressed = false;
int16_t lastX = 0, lastY = 0;
bool onUsb = true;
uint32_t lastUsbCheck = 0;
uint32_t lastBatteryCheck = 0;
int lastBacklight = -1;

// Udfører en Effects: kun den vigtigste haptiske hændelse (kontrakten i app.h), og gemning.
void run(const mtg::Effects& fx, uint32_t now) {
  if (fx.hapticCount > 0) hw::hapticsPlay(fx.haptics[0], app->settings().haptics);
  if (fx.saveDirty) throttle.markDirty(now);
  if (fx.saveNow) {
    throttle.markDirty(now);
    throttle.forceNow();
  }
}

void saveIfDue(uint32_t now) {
  if (!throttle.due(now)) return;
  if (hw::storeSave(app->toSaved())) throttle.saved(now);
}

void updateBattery(uint32_t now) {
  const mtg::BatteryEvent e = bat.update(hw::batteryPercent(), hw::charging());
  if (e == mtg::BatteryEvent::Warn15) {
    hw::hapticsPlay(mtg::HapticEvent::Warn, app->settings().haptics);
  } else if (e == mtg::BatteryEvent::Critical5) {
    run(app->flush(now), now);
    throttle.markDirty(now);
    throttle.forceNow();
  }
}

void handleGesture(const mtg::Gesture& g, uint32_t now) {
  switch (g.type) {
    case mtg::GestureType::Tap: run(app->onTap(g.x, g.y, now), now); break;
    case mtg::GestureType::LongPress: run(app->onLongPress(g.x, g.y, now), now); break;
    case mtg::GestureType::HoldTick: run(app->onHoldTick(now), now); break;
    case mtg::GestureType::CenterHold: run(app->onCenterHold(now), now); break;
    case mtg::GestureType::None: break;
  }
}

}  // namespace

void setup() {
  Serial.begin(115200);
  hw::backlightBegin();
  hw::displayBegin();
  hw::touchBegin();
  hw::hapticsBegin();
  hw::encoderBegin();

  mtg::SavedData saved;
  if (!hw::storeLoad(saved)) saved = mtg::defaultSaved();
  const uint32_t now = millis();
  app = new mtg::App(saved, now);
  power = new mtg::PowerManager(now);

  onUsb = hw::usbPowered();
  bat.update(hw::batteryPercent(), hw::charging());
  lastUsbCheck = lastBatteryCheck = now;

  ui::begin(lv_screen_active());
  ui::show(true);
  ui::render(*app, bat, now, 0);
  lv_timer_handler();  // tegn første billede, før lyset tændes
  lastBacklight = mtg::brightnessPercent(app->settings().brightnessStep);
  hw::backlightSet(static_cast<uint8_t>(lastBacklight));
}

void loop() {
  const uint32_t now = millis();

  // 1. Input.
  int16_t x = lastX, y = lastY;
  const bool pressed = hw::touchRead(x, y);
  if (pressed) {
    lastX = x;
    lastY = y;
  }
  int16_t detents = hw::encoderTakeDetents();

  // 2. Input, der vækker skærmen, ændrer ingenting (spec §9).
  const mtg::PowerState before = power->state();
  const bool newTouch = pressed && !wasPressed;
  if (newTouch || detents != 0) {
    if (power->onInput(now)) {
      if (pressed) gestures.swallowUntilRelease();
      detents = 0;
      if (before == mtg::PowerState::Sleep) hw::lightSleepExit();
    }
  }
  wasPressed = pressed;

  // 3. Hændelser til App.
  handleGesture(gestures.update(pressed, lastX, lastY, now), now);
  if (detents != 0) run(app->onEncoder(detents, now), now);

  // 4. Timere: læg ventende ændring sammen efter 2 s, timeouts.
  run(app->onTimer(now), now);

  // 6. Strøm og dvale.
  if (static_cast<uint32_t>(now - lastUsbCheck) >= kUsbPeriodMs) {
    lastUsbCheck = now;
    onUsb = hw::usbPowered();
  }
  const mtg::PowerState prev = power->state();
  const mtg::PowerState state = power->update(now, onUsb);
  if (state != prev) {
    if (prev == mtg::PowerState::Active) run(app->flush(now), now);
    if (state == mtg::PowerState::Sleep) hw::lightSleepEnter();
    if (state == mtg::PowerState::DeepSleep) {
      run(app->flush(now), now);
      hw::storeSave(app->toSaved());
      hw::deepSleepEnter();
    }
  }

  // 7. Batteri.
  if (static_cast<uint32_t>(now - lastBatteryCheck) >= kBatteryPeriodMs) {
    lastBatteryCheck = now;
    updateBattery(now);
  }

  // 8. Gemning, højst hvert 5. sekund.
  saveIfDue(now);

  // 9. Lys og skærm.
  const int bl = power->backlightPercent(mtg::brightnessPercent(app->settings().brightnessStep));
  if (bl != lastBacklight) {
    lastBacklight = bl;
    hw::backlightSet(static_cast<uint8_t>(bl));
  }
  if (state != mtg::PowerState::Sleep) {
    const uint32_t t0 = millis();
    ui::render(*app, bat, now, gestures.holdTicks());
    lv_timer_handler();
    const uint32_t dt = millis() - t0;
    if (dt >= kSlowFrameMs) Serial.printf("[ui] langsom frame: %lu ms\n", static_cast<unsigned long>(dt));
  }
  delay(state == mtg::PowerState::Sleep ? 20 : 5);
}
