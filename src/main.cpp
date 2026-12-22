// Værten: startskærm, MTG og pomodoro (spec pomodoro §2, §3, §6). Hovedløkken er MTG v1's (opgave 13)
// med det aktive modul i stedet for App. Al beslutningslogik ligger i lib/core og i modulerne
// (src/apps); her læses input, strøm og batteri styres, og der gemmes pr. modul og for sys.
#include <Arduino.h>
#include <lvgl.h>

#include "apps/launcher_module.h"
#include "apps/module.h"
#include "apps/mtg_module.h"
#include "apps/pomodoro/pomo_module.h"
#include "input.h"
#include "persist.h"
#include "platform.h"
#include "power.h"
#include "hw/hw.h"
#include "ui/ui.h"

namespace {

constexpr uint32_t kBatteryPeriodMs = 10000;
constexpr uint32_t kUsbPeriodMs = 1000;
constexpr uint32_t kSlowFrameMs = 40;  // skrives på seriel, så tegnetiden kan måles på boardet
constexpr const char* kSysNs = "sys";
constexpr const char* kSysKey = "state";

enum Slot : uint8_t { kLauncher, kMtg, kPomo, kSlotCount };
constexpr uint8_t kNoSwitch = 0xFF;

apps::LauncherModule launcherModule;
apps::MtgModule mtgModule;
apps::PomoModule pomoModule;
apps::Module* const modules[kSlotCount] = {&launcherModule, &mtgModule, &pomoModule};
mtg::SaveThrottle throttles[kSlotCount];  // hvert moduls egen blob, højst hvert 5. sekund

uint8_t active = kLauncher;
uint8_t pendingSwitch = kNoSwitch;  // goHome/open udføres efter den hændelse, der bad om det

mtg::SysSettings shared;  // sys: lysstyrke, haptik og den sidst brugte app
mtg::SysSettings savedSys;
mtg::SaveThrottle sysThrottle;

mtg::PowerManager* power = nullptr;
mtg::GestureDetector gestures;
mtg::BatteryMonitor bat;

uint32_t loopNow = 0;  // tiden for den aktuelle runde; værtens kald fra modulerne bruger den
bool wasPressed = false;
int16_t lastX = 0, lastY = 0;
bool onUsb = true;
uint32_t lastUsbCheck = 0;
uint32_t lastBatteryCheck = 0;
int lastBacklight = -1;

uint8_t slotFor(mtg::AppId app) { return app == mtg::AppId::Pomodoro ? kPomo : kMtg; }

struct HostImpl final : apps::Host {
  void haptic(mtg::HapticEvent e) override { hw::hapticsPlay(e, shared.haptics); }
  void alarm() override { hw::hapticsPlayAlarm(); }
  void markDirty() override { throttles[active].markDirty(loopNow); }
  void saveNow() override {
    throttles[active].markDirty(loopNow);
    throttles[active].forceNow();
  }
  // Pomodoro-alarmen: tænd skærmen til den valgte lysstyrke; næste rigtige input forbruges ikke.
  void wake() override {
    if (power->state() == mtg::PowerState::Sleep) hw::lightSleepExit();
    power->wake(loopNow);
  }
  // Trykket, der stoppede alarmen, slutter der: slip giver intet tryk, og at holde videre åbner ikke menuen.
  void endPress() override {
    if (wasPressed) gestures.swallowUntilRelease();
  }
  void goHome() override { pendingSwitch = kLauncher; }
  void open(mtg::AppId app) override { pendingSwitch = slotFor(app); }
  mtg::SysSettings& sys() override { return shared; }
};
HostImpl host;

// sys-blobben; mangler den (første opstart efter opdateringen), overtages MTG's gemte indstillinger.
void loadSys() {
  uint8_t buf[mtg::kEncodedMax];
  const size_t n = hw::blobLoad(kSysNs, kSysKey, buf, sizeof buf);
  if (n > 0 && mtg::decodeSys(buf, n, shared)) {
    savedSys = shared;
    return;
  }
  mtg::SavedData mtgSaved;
  shared = hw::storeLoad(mtgSaved) ? mtg::sysFromMtg(mtgSaved.settings) : mtg::defaultSys();
  savedSys = shared;
  sysThrottle.forceNow();  // skrives med det samme, så overtagelsen kun sker én gang
}

bool writeSys(uint32_t now) {
  uint8_t buf[mtg::kSysEncodedSize];
  const size_t n = mtg::encodeSys(shared, buf, sizeof buf);
  if (n == 0 || !hw::blobSave(kSysNs, kSysKey, buf, n)) return false;
  savedSys = shared;
  sysThrottle.saved(now);
  return true;
}

// sys gemmes kun ved ændring, højst hvert 5. sekund (eller med det samme, når en app åbnes).
void saveSysIfDue(uint32_t now) {
  if (!mtg::sameSys(shared, savedSys)) sysThrottle.markDirty(now);
  if (sysThrottle.due(now)) writeSys(now);
}

// Et modul, der er forladt med en ventende gemning, gemmes stadig, når tidsgrænsen tillader det.
void saveModulesIfDue(uint32_t now) {
  for (uint8_t i = 0; i < kSlotCount; ++i) {
    if (throttles[i].due(now) && modules[i]->save(now)) throttles[i].saved(now);
  }
}

void switchTo(uint8_t slot, uint32_t now) {
  if (slot == active) return;
  modules[active]->leave(now);
  saveModulesIfDue(now);  // leave beder om saveNow, når der er noget at gemme
  active = slot;
  gestures = mtg::GestureDetector(modules[active]->centerRadius());
  modules[active]->enter(now);
  if (slot != kLauncher) {
    shared.lastApp = slot == kPomo ? mtg::AppId::Pomodoro : mtg::AppId::Mtg;
    if (!mtg::sameSys(shared, savedSys)) sysThrottle.forceNow();
  }
}

void updateBattery(uint32_t now) {
  const mtg::BatteryEvent e = bat.update(hw::batteryPercent(), hw::charging());
  if (e == mtg::BatteryEvent::Warn15) {
    host.haptic(mtg::HapticEvent::Warn);
  } else if (e == mtg::BatteryEvent::Critical5) {
    modules[active]->flush(now);
    host.saveNow();
    if (!mtg::sameSys(shared, savedSys)) writeSys(now);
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

  const uint32_t now = millis();
  loopNow = now;
  loadSys();
  power = new mtg::PowerManager(now);

  onUsb = hw::usbPowered();
  bat.update(hw::batteryPercent(), hw::charging());
  lastUsbCheck = lastBatteryCheck = now;

  // Skærmen gøres sort, før app-UI'erne bygges skjult; enheden starter altid på startskærmen
  // med den sidst brugte app valgt (spec §2).
  ui::styleScreen(lv_screen_active());
  for (apps::Module* m : modules) m->begin(host, lv_screen_active());
  active = kLauncher;
  gestures = mtg::GestureDetector(modules[active]->centerRadius());
  modules[active]->enter(now);
  modules[active]->render(bat, now, 0);
  lv_timer_handler();  // tegn første billede, før lyset tændes
  lastBacklight = mtg::brightnessPercent(shared.brightnessStep);
  hw::backlightSet(static_cast<uint8_t>(lastBacklight));
}

void loop() {
  const uint32_t now = millis();
  loopNow = now;
  apps::Module& app = *modules[active];

  // 1. Input.
  int16_t x = lastX, y = lastY;
  const bool pressed = hw::touchRead(x, y);
  if (pressed) {
    lastX = x;
    lastY = y;
  }
  int16_t detents = hw::encoderTakeDetents();

  // 2. Input, der vækker skærmen, ændrer ingenting (spec §9; gælder alle apps og startskærmen).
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

  // 3. Hændelser til det aktive modul. Har en gestus bedt om Home eller en app, får det gamle modul
  // ikke mere i denne runde.
  app.onGesture(gestures.update(pressed, lastX, lastY, now), now);
  if (detents != 0 && pendingSwitch == kNoSwitch) app.onEncoder(detents, now);

  // 4. Timere. Kun det aktive modul (pomodoro sættes på pause, når den forlades).
  if (pendingSwitch == kNoSwitch) app.onTimer(now);

  // 5. Skift app (Home, eller tryk på startskærmen).
  if (pendingSwitch != kNoSwitch) {
    const uint8_t slot = pendingSwitch;
    pendingSwitch = kNoSwitch;
    switchTo(slot, now);
  }
  apps::Module& current = *modules[active];

  // 6. Strøm og dvale efter det aktive moduls regler.
  if (static_cast<uint32_t>(now - lastUsbCheck) >= kUsbPeriodMs) {
    lastUsbCheck = now;
    onUsb = hw::usbPowered();
  }
  const mtg::PowerState prev = power->state();
  const mtg::PowerState state = power->update(now, onUsb, current.policy(now));
  if (state != prev) {
    if (prev == mtg::PowerState::Active) current.flush(now);
    if (state == mtg::PowerState::Sleep) hw::lightSleepEnter();
    // USB sat i, mens skærmen var slukket: skærmen tændes igen (lyset sættes i trin 9).
    if (prev == mtg::PowerState::Sleep && state != mtg::PowerState::DeepSleep) hw::lightSleepExit();
    if (state == mtg::PowerState::DeepSleep) {
      current.flush(now);
      for (apps::Module* m : modules) m->save(now);
      if (!mtg::sameSys(shared, savedSys)) writeSys(now);
      hw::deepSleepEnter();
    }
  }

  // 7. Batteri.
  if (static_cast<uint32_t>(now - lastBatteryCheck) >= kBatteryPeriodMs) {
    lastBatteryCheck = now;
    updateBattery(now);
  }

  // 8. Gemning, højst hvert 5. sekund pr. blob.
  saveModulesIfDue(now);
  saveSysIfDue(now);

  // 9. Lys og skærm.
  const int bl = power->backlightPercent(mtg::brightnessPercent(shared.brightnessStep));
  if (bl != lastBacklight) {
    lastBacklight = bl;
    hw::backlightSet(static_cast<uint8_t>(bl));
  }
  if (state != mtg::PowerState::Sleep) {
    const uint32_t t0 = millis();
    current.render(bat, now, gestures.holdTicks());
    lv_timer_handler();
    const uint32_t dt = millis() - t0;
    if (dt >= kSlowFrameMs) Serial.printf("[ui] langsom frame: %lu ms\n", static_cast<unsigned long>(dt));
  }
  delay(state == mtg::PowerState::Sleep ? 20 : 5);
}
