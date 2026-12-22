# Flere apps og pomodoro v1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Gør firmwaren til en platform med flere apps og en startskærm, og tilføj en pomodoro-timer som app nummer to. MTG-appen skal opføre sig som før, bortset fra `Home` i menuen.

**Architecture:** Som i MTG v1: al beslutningslogik ligger i ren C++ i `lib/core/` og testes native. Nyt er en tynd værtslag i `src/apps/`: et fælles `Module`-interface, som `main.cpp` kalder, og tre moduler (launcher, MTG og pomodoro), der hver pakker deres logik og UI ind. Hardwaren i `src/hw/` genbruges uændret, bortset fra generisk NVS-lager og et alarm-mønster til haptikken.

**Tech Stack:** Uændret fra MTG v1 (PlatformIO, pioarduino 61.04.00, LVGL 9.2, egne drivere, Unity).

**Spec:** `docs/design-pomodoro-v1.md` (nyt) og `docs/design-v1.md` (MTG). Paragrafnumre (§) nedenfor henviser til `design-pomodoro-v1.md`, medmindre andet står.

**Forrige plan:** `docs/superpowers/plans/2026-12-21-mtg-life-counter-v1.md`. Dens Global Constraints gælder stadig, også reglerne for `lib/core` og tidssammenligninger.

## Global Constraints

- Alt fra MTG-planens Global Constraints gælder.
- MTG's NVS-navnerum `mtg`, nøgle `state`, og dens format (`kSchemaVersion = 1`, 43 bytes) ændres ikke. Et gemt spil skal overleve opdateringen.
- Nye navnerum: `sys` (fælles indstillinger og sidst brugte app) og `pomo` (pomodoro). Hver blob har version og CRC32 som MTG's, og en ugyldig blob giver standardværdier.
- `MenuItem` i MTG får `Home` mellem `Haptics` og `Close`.
- UI-tekster er på engelsk og står i `src/ui/strings.h` (MTG og fælles) og `src/apps/pomodoro/pomo_strings.h`.
- Pomodoro-timing: standard 25/5/15 min og 4 runder; grænser 1–90 min og 2–6 runder; dæmp efter 60000 ms, mens timeren kører; alarm gentages hvert 30000 ms i op til 300000 ms; resttid gemmes hvert 60000 ms, mens den kører.
- Hold på tallet i pomodoro: radius 110 px fra centrum, 1000 ms med tik hvert 250 ms (samme konstanter som MTG).
- Alarm-haptik: tre vibrationer af ca. 200 ms med ca. 200 ms pause, i ét DRV2605-sekvensforløb.
- Pomodoro-farver: arbejde `#E69F00`, kort pause `#56B4E9`, lang pause `#009E73` (pladsfarverne fra MTG).

## Review Focus

1. **MTG uændret:** alle eksisterende 115 tests består med kun de nødvendige ændringer for `Home`. Et gemt MTG-spil fra v1 kan fortsættes efter opdateringen.
2. **Tid i pomodoro:** resttiden beregnes ud fra `nowMs` og må ikke drive ved mange korte loop-gennemløb, pause og fortsæt, eller når `millis()` løber rundt. Pause må ikke tælle med.
3. **Første input ved alarm og dæmpning:** det input, der stopper alarmen eller vækker skærmen, må aldrig starte, pausere eller ændre en periode.
4. **Strømsvigt:** efter genstart står en kørende periode på pause med den sidst gemte resttid. En ødelagt `pomo`- eller `sys`-blob giver standardværdier uden crash.
5. **Dvale:** ingen dyb dvale, mens pomodoro kører, står på pause eller har alarm. På USB slukker skærmen aldrig, mens timeren kører.

---

## Filstruktur

```
lib/core/
  platform.h/.cpp        AppId, SysSettings + encode/decode, PowerPolicy
  power.h/.cpp           PowerManager::update(now, onUsb, policy)            (ændret)
  input.h/.cpp           GestureDetector med valgfri radius for midten       (ændret)
  launcher.h/.cpp        karrusel-logik
  pomodoro.h/.cpp        Pomodoro: tilstande, tid, alarm, menu, Effects
  pomo_persist.h/.cpp    encode/decode af pomodoro-tilstand
  app.h/.cpp             MTG: MenuItem::Home, Effects::goHome, setSettings  (ændret)
src/apps/
  module.h               Module-interface og Host
  launcher_module.*      startskærm (logik + UI)
  mtg_module.*           MTG (App + src/ui)
  pomodoro/pomo_module.* pomodoro (logik + UI)
  pomodoro/pomo_strings.h
src/ui/                  MTG-UI + fælles hjælpere (ui_internal.h, theme.h)    (ændret: rodcontainer)
src/ui/icons/            genererede app-ikoner (A8)
src/hw/store.cpp         + blobLoad/blobSave                                  (ændret)
src/hw/haptics.cpp       + hapticsPlayAlarm                                   (ændret)
src/main.cpp             vært: launcher, moduler, strøm pr. politik            (omskrevet)
src/uisnap/main.cpp      + scener for startskærm og pomodoro                   (ændret)
tools/fonts/gen_fonts.sh + ':' i cifferfontene                                 (ændret)
tools/icons/gen_app_icons.py
docs/acceptance-pomodoro-v1.md
```

---

### Task 1: Platform-kerne (fælles indstillinger, strømpolitik, radius for midten)

**Files:**
- Create: `lib/core/platform.h/.cpp`, `test/test_platform/test_main.cpp`
- Modify: `lib/core/power.h/.cpp`, `lib/core/input.h/.cpp`, `test/test_power/test_main.cpp`, `test/test_input/test_main.cpp`

**Interfaces:**

```cpp
namespace mtg {
enum class AppId : uint8_t { Mtg, Pomodoro };
constexpr uint8_t kAppCount = 2;
struct SysSettings { uint8_t brightnessStep; bool haptics; AppId lastApp; };
SysSettings defaultSys();                                    // trin 2, haptik til, Mtg
constexpr size_t kSysEncodedSize = /* version(2) + 3 + crc(4) */ 9;
size_t encodeSys(const SysSettings&, uint8_t* buf, size_t cap);
bool decodeSys(const uint8_t* buf, size_t len, SysSettings& out);  // false -> out urørt

struct PowerPolicy { uint32_t dimAfterMs; bool sleepOnBattery; bool deepSleepAllowed; };
constexpr PowerPolicy kDefaultPolicy{kDimAfterMs, true, true};   // MTG og startskærm
}
```

- `PowerManager::update(nowMs, onUsb, const PowerPolicy& p)`: dæmpning efter `p.dimAfterMs`; Sleep kun hvis `p.sleepOnBattery && !onUsb`; DeepSleep kun hvis `p.deepSleepAllowed`. Den gamle `update(nowMs, onUsb)` kalder den nye med `kDefaultPolicy`, så eksisterende tests består uændret.
- Hvis politikken skifter, så DeepSleep ikke længere er tilladt, mens tilstanden er Sleep, bliver den i Sleep.
- `void PowerManager::wake(uint32_t nowMs)`: sætter Active og nulstiller tiden uden input, men uden opvågnings-grace, så det næste rigtige input ikke forbruges. Bruges, når pomodoro-alarmen tænder skærmen.
- `GestureDetector(int16_t centerRadius = kCenterZoneR)`. `inCenterZone(x, y, r)` får en overload med radius.

- [ ] **Step 1: Tests:** `test_sys_roundtrip`, `test_sys_rejects_bad_crc_version_and_app`, `test_policy_dim_after_custom`, `test_policy_no_sleep`, `test_policy_no_deep_sleep`, `test_wake_has_no_grace`, `test_center_radius_custom` (et tryk 100 px fra centrum er "midte" med radius 110 og ikke med standardradius).
- [ ] **Step 2: Run** `pio test -e native` → FAIL.
- [ ] **Step 3: Implementér.**
- [ ] **Step 4: Run** `pio test -e native` → alle PASS, også de 115 eksisterende.
- [ ] **Step 5: Commit** `git commit -m "Platform: fælles indstillinger, strømpolitik og radius for midten"`

### Task 2: Startskærm-logik

**Files:** Create `lib/core/launcher.h/.cpp`, `test/test_launcher/test_main.cpp`

```cpp
namespace mtg {
struct LauncherEffects { HapticEvent haptic; bool hasHaptic = false; bool open = false; };
class Launcher {
 public:
  explicit Launcher(AppId selected);
  LauncherEffects onEncoder(int16_t detents);  // klemt til [0, kAppCount-1]; Tick ved skift, Bump ved stop
  LauncherEffects onTap();                     // open = true, Select
  AppId selected() const;
};
}
```

- [ ] **Step 1: Tests:** `test_starts_on_given_app`, `test_turn_moves_one_per_detent`, `test_clamps_with_bump`, `test_tap_opens_selected`.
- [ ] **Step 2–4:** FAIL → implementér → PASS.
- [ ] **Step 5: Commit** `git commit -m "Startskærm: karrusel-logik"`

### Task 3: Pomodoro-logik

**Files:** Create `lib/core/pomodoro.h/.cpp`, `test/test_pomodoro/test_main.cpp`

```cpp
namespace mtg {
enum class Phase : uint8_t { Focus, Break, LongBreak };
enum class PomoState : uint8_t { Waiting, Running, Paused, Alarm };
enum class PomoScreen : uint8_t { Timer, Menu };
enum class PomoItem : uint8_t { Skip, Stop, Focus, Break, LongBreak, Rounds, Alarm, ResetCount, Brightness, Haptics, Home, Close };
struct PomoConfig { uint8_t focusMin, breakMin, longMin, rounds; bool alarm; };
PomoConfig defaultPomoConfig();  // 25, 5, 15, 4, true

struct PomoEffects {
  HapticEvent haptic; bool hasHaptic = false;
  bool alarm = false;        // spil alarm-mønsteret nu (kun hvis config.alarm)
  bool wake = false;         // tænd skærmen (alarmen starter)
  bool saveDirty = false, saveNow = false;
  bool goHome = false;
};

class Pomodoro {
 public:
  Pomodoro(const PomoConfig& c, uint32_t nowMs);
  PomoEffects onTap(uint32_t nowMs);          // Timer: start/pause/fortsæt/start næste; Menu: vælg
  PomoEffects onEncoder(int16_t d, uint32_t nowMs);
  PomoEffects onCenterHold(uint32_t nowMs);   // åbner menuen
  PomoEffects onHoldTick(uint32_t nowMs);     // Tick
  PomoEffects onTimer(uint32_t nowMs);        // periodens slutning, alarm-gentagelse, menu-timeout, gem hvert minut
  PomoEffects leave(uint32_t nowMs);          // Running -> Paused, saveNow
  // view model
  PomoScreen screen() const; PomoState state() const; Phase phase() const;
  uint32_t remainingMs(uint32_t nowMs) const;  // Waiting: næste periodes længde
  uint32_t periodMs() const;                   // fuld længde af den aktuelle periode (til ringen)
  uint32_t overtimeMs(uint32_t nowMs) const;   // kun i Alarm
  uint8_t roundDone() const;                   // afsluttede arbejdsperioder i denne runde (0..rounds-1)
  uint16_t completedCount() const;
  const PomoConfig& config() const; PomoItem menuItem() const; bool editing() const;
  bool alarmSilenced() const;                  // første input i Alarm er brugt
  // fælles indstillinger vises i menuen, men ejes af værten
  void setSys(uint8_t brightnessStep, bool haptics); uint8_t brightnessStep() const; bool haptics() const;
};
}
```

Adfærd (§4, §5, §7):
- Running gemmer `endMs`; Paused gemmer `remainingMs`. `remainingMs` udregnes altid fra `nowMs`.
- Drej i Waiting ændrer kun den næste periodes længde (1–90 min, Bump ved grænse), uden at ændre `config`. Drej i Running, Paused og Alarm gør ingenting og giver ingen haptik.
- Når `remainingMs` når 0: state Alarm, `wake`, `alarm` og `saveNow`. Afsluttet Focus øger `completedCount` og `roundDone`; efter `rounds` arbejdsperioder er næste fase LongBreak, og `roundDone` nulstilles, når den lange pause er afsluttet.
- I Alarm: `onTimer` sætter `alarm` hvert 30000 ms, indtil 300000 ms er gået. Første `onTap`/`onEncoder` sætter `alarmSilenced` og gør intet andet. Næste `onTap` starter den næste periode (Running).
- Menu: Skip (afslut perioden, Waiting på næste, en sprunget Focus tæller ikke), Stop (Waiting på samme periode, fuld længde), værdipunkter med tryk og drej, Alarm on/off, Reset count, Brightness, Haptics, Home (`goHome`), Close. Menu-timeout 10000 ms. Timeren kører videre, mens menuen er åben.
- `onTimer` i Running giver `saveDirty` hvert 60000 ms.

- [ ] **Step 1: Tests** (mindst): `test_start_runs_and_counts_down`, `test_pause_freezes_time`, `test_resume_continues`, `test_many_small_timer_calls_no_drift`, `test_wraparound_millis`, `test_period_end_alarm_and_wake`, `test_first_input_in_alarm_only_silences`, `test_second_tap_starts_next_phase`, `test_alarm_repeats_every_30s_until_5min`, `test_long_break_after_rounds`, `test_turn_in_waiting_sets_next_length_only`, `test_turn_while_running_does_nothing`, `test_menu_skip_does_not_count_focus`, `test_menu_stop_resets_period`, `test_menu_edit_focus_minutes_clamped`, `test_menu_timeout`, `test_menu_home_sets_go_home`, `test_leave_pauses_running`, `test_save_dirty_every_minute`.
- [ ] **Step 2–4:** FAIL → implementér → PASS.
- [ ] **Step 5: Commit** `git commit -m "Pomodoro: tilstande, tid, alarm og menu"`

### Task 4: Pomodoro-gemning

**Files:** Create `lib/core/pomo_persist.h/.cpp`, `test/test_pomo_persist/test_main.cpp`

```cpp
struct PomoSaved { PomoConfig config; Phase phase; PomoState state; uint32_t remainingMs; uint8_t roundDone; uint16_t completed; };
size_t encodePomo(const PomoSaved&, uint8_t* buf, size_t cap);  // version + felter + crc32
bool decodePomo(const uint8_t* buf, size_t len, PomoSaved& out);
```

- `Pomodoro::toSaved(nowMs)` og `static Pomodoro Pomodoro::fromSaved(const PomoSaved&, nowMs)` tilføjes her.
- `toSaved` gemmer Running som Paused med aktuel resttid, og Alarm som Waiting på næste fase. `fromSaved` starter aldrig i Running.

- [ ] **Step 1: Tests:** `test_roundtrip`, `test_running_saved_as_paused`, `test_alarm_saved_as_waiting_next`, `test_rejects_bad_crc_version_and_ranges`.
- [ ] **Step 2–4:** FAIL → implementér → PASS.
- [ ] **Step 5: Commit** `git commit -m "Pomodoro: gemning"`

### Task 5: MTG: Home og fælles indstillinger

**Files:** Modify `lib/core/app.h/.cpp`, `test/test_app_menu/test_main.cpp`

- `MenuItem::Home` mellem `Haptics` og `Close`. Valg giver `Effects::goHome = true`, lægger ventende ændring sammen (commit) og forlader menuen til bordet.
- `void App::setSettings(const Settings&)`: værten skriver de fælles indstillinger ind ved `enter`. `settings()` læses tilbage efter `Brightness`/`Haptics`.
- [ ] **Step 1: Tests:** `test_menu_home_goes_home_and_commits_pending`, `test_set_settings_applies`; ret de tests, der antager at `Close` er sidste punkt efter `Haptics`, så de navigerer via enum-værdierne.
- [ ] **Step 2–4:** FAIL → implementér → alle PASS.
- [ ] **Step 5: Commit** `git commit -m "MTG: Home i menuen og fælles indstillinger"`

### Task 6: Fonte, ikoner og fælles UI

**Files:** Modify `tools/fonts/gen_fonts.sh`, `src/ui/fonts/*`, `src/ui/ui.h/.cpp`, `src/ui/list_view.cpp`, `src/ui/strings.h`. Create `tools/icons/gen_app_icons.py`, `src/ui/icons/icon_mtg.c`, `src/ui/icons/icon_pomodoro.c`

- Cifferfontene får `:` med (range `0x2B,0x2D,0x30-0x3A,0x2212`) og genereres igen.
- `gen_app_icons.py` tegner A8-ikoner på 96×96: MTG = hjerte med "20" skåret ud, pomodoro = stopur (cirkel, knap foroven, viser). Ingen varemærker.
- MTG-UI'et bygges under en rodcontainer: `ui::begin(lv_obj_t* parent)` og `ui::show(bool)`. MTG-menuen viser `Home`.
- [ ] **Step 1:** Generér fonte og ikoner. **Step 2:** Refaktorér. **Step 3:** `pio run -e uisnap` og eksisterende MTG-snapshots er uændrede (bortset fra menuen). **Step 4: Commit.**

### Task 7: Startskærm- og pomodoro-UI

**Files:** Create `src/apps/launcher_ui.*`, `src/apps/pomodoro/pomo_ui.*`, `src/apps/pomodoro/pomo_strings.h`. Modify `src/uisnap/main.cpp`, `platformio.ini` (uisnap filter)

- Startskærm (§2): ikon i midten, navn under, nabo-ikoner dæmpet og delvist uden for skærmen, prikker nederst.
- Pomodoro (§5, §7): `mm:ss` i `num_110`, ring (`lv_arc`, 8 px) i fasens farve, der løber ned mod uret, fase-ord, prikker for runden, `Tap to start`, grå `Paused`, alarmtekst og `+m:ss` i gråt. Holde-ringen ved hold på tallet. Menuen genbruger listen fra `list_view` eller en tilsvarende liste med scroll, så 12 punkter kan vises (vis 5–6 punkter omkring det valgte).
- uisnap-scener: startskærm med hver app valgt, pomodoro venter, kører, pause, alarm med overtid, menu, og redigering af `Focus`.
- [ ] **Step 1:** Implementér. **Step 2:** Tegn snapshots og gennemse dem. **Step 3:** `pio run -e knob` → SUCCESS. **Step 4: Commit.**

### Task 8: Hardware: generisk lager og alarm-haptik

**Files:** Modify `src/hw/hw.h`, `src/hw/store.cpp`, `src/hw/haptics.cpp`

```cpp
namespace hw {
size_t blobLoad(const char* ns, const char* key, uint8_t* buf, size_t cap);  // 0 = intet
bool blobSave(const char* ns, const char* key, const uint8_t* buf, size_t len);
void hapticsPlayAlarm();  // 47,47,wait 200 ms,47,47,wait 200 ms,47,47 i sekvens-slots 0-7
}
```

- `storeLoad`/`storeSave` (MTG) bruger `blobLoad`/`blobSave` med `mtg`/`state`, så formatet er uændret.
- [ ] **Step 1:** Implementér. **Step 2:** `pio run -e knob` og `-e hwtest` → SUCCESS. **Step 3: Commit.**

### Task 9: Vært: moduler og hovedløkke

**Files:** Create `src/apps/module.h`, `src/apps/launcher_module.*`, `src/apps/mtg_module.*`, `src/apps/pomodoro/pomo_module.*`. Modify `src/main.cpp`

```cpp
struct Host {                      // implementeres i main.cpp
  virtual void haptic(mtg::HapticEvent e) = 0;   // respekterer sys.haptics
  virtual void alarm() = 0;                      // ignorerer sys.haptics
  virtual void markDirty() = 0; virtual void saveNow() = 0;
  virtual void wake() = 0;                       // som input: tænd skærmen, men uden at forbruge input
  virtual void goHome() = 0; virtual void open(mtg::AppId) = 0;
  virtual mtg::SysSettings& sys() = 0;
};
class Module {
 public:
  virtual void begin(Host&, lv_obj_t* parent) = 0;  // indlæs egen tilstand, byg UI skjult
  virtual void enter(uint32_t nowMs) = 0;           // vis; MTG: setSettings(sys)
  virtual void leave(uint32_t nowMs) = 0;           // flush + gem; pomodoro pauser
  virtual void onGesture(const mtg::Gesture&, uint32_t nowMs) = 0;
  virtual void onEncoder(int16_t d, uint32_t nowMs) = 0;
  virtual void onTimer(uint32_t nowMs) = 0;
  virtual void flush(uint32_t nowMs) = 0;           // før dæmpning og dyb dvale
  virtual void save() = 0;                          // skriv egen blob nu
  virtual mtg::PowerPolicy policy() const = 0;
  virtual int16_t centerRadius() const = 0;         // MTG 65, pomodoro 110, launcher 65
  virtual void render(const mtg::BatteryMonitor&, uint32_t nowMs, uint8_t holdTicks) = 0;
};
```

- `main.cpp` som i MTG v1, men med det aktive modul i stedet for `App`:
  - Ved opstart: indlæs `sys`. Findes den ikke, opret den fra MTG's gemte `Settings` (migrering) eller `defaultSys()`. Start på startskærmen med `sys.lastApp` valgt.
  - `open(app)`: `leave` på det aktive modul, `enter` på det nye, `sys.lastApp = app`, gem `sys`. `goHome`: `leave` og vis startskærmen.
  - Ændrer et modul lysstyrke eller haptik (MTG-/pomodoro-menuen), skrives de til `sys` og gemmes.
  - GestureDetector genskabes med modulets `centerRadius()` ved skift.
  - `power.update(now, onUsb, activeModule.policy())`. Pomodoro: Running → `{60000, true, false}`; Paused/Alarm → `{kDimAfterMs, false, false}`; Waiting → `kDefaultPolicy`.
  - `wake()` fra pomodoro-alarmen: `lightSleepExit()` hvis Sleep, og `PowerManager::wake(now)` (Task 1).
  - Gemning pr. modul med `SaveThrottle` (højst hvert 5 s), og `sys` gemmes kun ved ændring.
- [ ] **Step 1:** Implementér. **Step 2:** `pio run -e knob` → SUCCESS, `pio test -e native` → PASS. **Step 3: Commit.**

### Task 10: Accepttest på boardet

**Files:** Create `docs/acceptance-pomodoro-v1.md`

- Tjekliste med én linje pr. punkt i §2–§7 og Review Focus 1–5, formuleret som handling og forventet resultat.
- [x] **Step 1:** Skriv tjeklisten. **Step 2 (delvist ✓ 2026-12-22):** Byg `mtg-knob.bin`, brugeren flasher og gennemgår. Startskærm og pomodoro kører på boardet; fuld gennemgang af tjeklisten udestår. Et gemt MTG-spil fra før opdateringen skal kunne fortsættes. **Step 3:** Ret fejl. **Step 4: Commit.**
