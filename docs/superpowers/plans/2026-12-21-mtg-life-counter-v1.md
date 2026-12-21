# MTG-livstæller v1 Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Firmware til Waveshare ESP32-S3-Knob-Touch-LCD-1.8, der fungerer som offline MTG-livstæller for 2–4 spillere med liv, poison og commander damage.

**Architecture:** Al spillogik ligger i ren C++ uden Arduino-afhængigheder i `lib/core/` og testes på værtsmaskinen med `pio test -e native` (Unity). Hardwaren (skærm, touch, encoder, haptik, baggrundslys, batteri, NVS, dvale) er tynde adaptere i `src/hw/`. UI'et i `src/ui/` tegner kun ud fra `App`'s view model. `src/main.cpp` binder det sammen: input → `PowerManager` → `GestureDetector` → `App` → `Effects` (haptik, gem, gentegn).

**Tech Stack:** PlatformIO, pioarduino-platformen (Arduino core 3.x / ESP-IDF 5.x), LVGL 9.2, egen ST77916-driver over QSPI (`src/hw/lcd_qspi.*`, esp_lcd), Adafruit DRV2605 Library, egen encoder-aflæsning (esp_timer, 3 ms), Arduino `Preferences` (NVS), Unity (native-test).

**Spec:** `docs/design-v1.md`. Læs den før hver opgave. Paragrafnumre (§) nedenfor henviser til den.

## Global Constraints

- Kun ESP32-S3. Den ekstra ESP32-coprocessor på boardet røres ikke, og den flashes ikke.
- Ingen netværk: Wi-Fi og BLE initialiseres aldrig.
- Alt i `lib/core/` må kun inkludere C/C++-standardbiblioteket. Ingen `Arduino.h` og ingen `millis()`, så tid gives altid som parameteren `uint32_t nowMs`.
- Tidssammenligninger laves altid som `(uint32_t)(now - then) >= interval`, så de tåler, at `millis()` løber rundt.
- UI-tekster er på engelsk og står kun i `src/ui/strings.h`: `Continue`, `New game`, `Undo`, `New setup`, `Same as last`, `Change`, `Brightness`, `Haptics`, `Close`, `Charge`, `Standard`, `Commander`, `Custom`, `poison`, `commander`, `on`, `off`.
- Startliv: `Standard` = 20, `Commander` = 40, `Custom` = 1–99. Spillere: 2–4.
- Timing: commit af ventende ændring efter 2000 ms, detaljevisningen timeout efter 5000 ms, vinduet til at fortryde nyt spil er 10000 ms, holdet i midten 1000 ms med tik hvert 250 ms (ændret fra 2000/500 efter test på boardet), gem højst hvert 5000 ms.
- Dødelige grænser: poison ≥ 10, commander damage ≥ 21 fra samme commander. Markering ved commander damage ≥ 15.
- Fortryd-historik: 30 snapshots, kun i RAM.
- Dæmpning efter 3 min, dvale efter 15 min (kun på batteri), dyb dvale 60 min efter dvale (kun på batteri). Dæmpet lysstyrke er 30 %.
- Lysstyrke: 5 trin, 20/40/60/80/100 %, og standard er trin 2 (60 %).
- Pladsfarver: `#E69F00`, `#56B4E9`, `#009E73`, `#CC79A7`. Den dødelige tilstand har baggrunden `#8B0000`. Ingen anden brug af rød end den dødelige tilstand og batteribuen ved 15 %.
- Haptiske ROM-effekter: Tick 24, Select 4, Double 10, Bump 7, Confirm 1, Lethal 47 (ca. 400 ms), Warn 12.
- Backuppen af fabriksfirmwaren blev fravalgt af brugeren 2026-12-21 (se spec §1). Task 1 Step 3 og 6 udgår.

## Review Focus

1. **Hurtig drejning:** mange hak i ét loop-gennemløb skal give den præcise sum i den ventende ændring, aldrig gå ud over grænserne og give højst ét `Tick` pr. kald. Test: `test_app_play/test_encoder_burst_clamps_at_floor` (Task 9).
2. **Input, der vækker skærmen:** den der drejer eller trykker for at vække skærmen, må ikke ændre noget, heller ikke ved fortsat drejning lige efter eller ved at holde fingeren, så det bliver til et langt tryk. Test: `test_power/test_wake_grace_consumes_input` (Task 7) og `test_input/test_swallow_until_release` (Task 5).
3. **Ventende ændring ved skift:** at vælge en anden spiller, åbne detaljevisningen eller menuen, eller dæmpe skærmen, mens der står `−3`, skal lægge ændringen sammen på det *oprindelige* mål først. Test: `test_app_play/test_switch_target_commits_pending_first` (Task 9).
4. **Ødelagt eller gammel NVS-blob** (strømmen gik under skrivning, eller en ny firmware har ændret skemaet): enheden skal starte i opsætningen med standardindstillinger og ikke crashe eller vise vrøvl. Test: `test_persist/test_decode_rejects_*` (Task 6).
5. **Færre spillere i næste spil:** valgt sæde 3, og så et nyt spil med 2 spillere. Valget og detaljevisningen må ikke pege på et sæde, der ikke findes, og commander-kilder må kun være modstandere. Test: `test_app_menu/test_new_setup_fewer_players_clears_selection` (Task 10).

---

## Filstruktur

```
platformio.ini                 envs: knob (firmware), bringup (hardwaretest), native (tests)
partitions.csv                 16 MB, NVS 24 KB
scripts/backup_factory.sh      backup af fabriksfirmwaren og partitionstabellen
lib/core/                      ren C++, testet native
  game.h/.cpp                  GameConfig, GameState, apply(), grænser
  pending.h/.cpp               ventende ændring og 2 s-commit
  history.h/.cpp               fortryd-ringbuffer (30 snapshots)
  geometry.h/.cpp              sektor- og ring-hittest, vinkler
  input.h/.cpp                 GestureDetector (tap/langt tryk/hold i midten)
  persist.h/.cpp               SavedData, encode/decode, CRC32, SaveThrottle
  power.h/.cpp                 PowerManager, BatteryMonitor, lipoPercent
  haptic_map.h/.cpp            HapticEvent → ROM-effekt, shouldPlay
  app.h/.cpp                   App: skærme, flows, Effects
test/test_<modul>/test_main.cpp
src/board/pins.h               pins og konstanter fra Task 2
src/bringup/bringup.cpp        hardwaretest (kun env bringup)
src/hw/display.*  touch.*  encoder.*  haptics.*  backlight.*  battery.*  store.*  sleep.*
src/ui/ui.*  table_view.*  detail_view.*  menu_view.*  setup_view.*  boot_view.*  theme.h  strings.h  fonts/
src/main.cpp
tools/fonts/gen_fonts.sh
docs/acceptance-v1.md          manuel accepttest på enheden
```

---

### Task 1: Projektskelet, partitioner og backup af fabriksfirmwaren

**Files:**
- Create: `platformio.ini`, `partitions.csv`, `scripts/backup_factory.sh`, `.gitignore`, `README.md`, `src/main.cpp` (tom `setup()`/`loop()`), `test/test_sanity/test_main.cpp`

**Interfaces:**
- Produces: envs `knob`, `bringup`, `native`, og `lib/core/` som bibliotekssti for native.

- [ ] **Step 1: `platformio.ini`**

```ini
[platformio]
default_envs = knob

[esp32s3]
platform = https://github.com/pioarduino/platform-espressif32/releases/download/<SENESTE-STABILE>/platform-espressif32.zip  ; pin en konkret release
board = esp32-s3-devkitc-1
framework = arduino
board_build.flash_size = 16MB
board_upload.flash_size = 16MB
board_build.arduino.memory_type = qio_opi   ; verificeres i Task 2 (8 MB PSRAM forventes octal)
board_build.partitions = partitions.csv
build_flags = -DBOARD_HAS_PSRAM -DLV_CONF_INCLUDE_SIMPLE -Isrc -Iinclude
monitor_speed = 115200
lib_deps =
  lvgl/lvgl@~9.2.2
  adafruit/Adafruit DRV2605 Library@^1.2.4

[env:knob]
extends = esp32s3
build_src_filter = +<*> -<bringup/>

[env:bringup]
extends = esp32s3
build_src_filter = +<bringup/> +<board/>

[env:native]
platform = native
test_framework = unity
build_flags = -std=gnu++17 -Wall -Wextra
lib_compat_mode = off
```

- [ ] **Step 2: `partitions.csv`**

```
# Name,   Type, SubType, Offset,  Size
nvs,      data, nvs,     0x9000,  0x6000
phy_init, data, phy,     0xf000,  0x1000
factory,  app,  factory, 0x10000, 0x7F0000
```

- [ ] **Step 3: `scripts/backup_factory.sh PORT`**

Kører i rækkefølge, og stopper ved fejl (`set -euo pipefail`):
1. `esptool.py --chip esp32s3 --port "$PORT" -b 921600 read_flash 0 0x1000000 backup/factory_backup.bin`
2. Kører det samme en gang til til `backup/factory_backup_2.bin` og sammenligner `sha256sum`. Hvis de er forskellige, stopper scriptet med en fejl.
3. `dd` udtrækker `0x8000`–`0x8FFF` til `backup/partitions_factory.bin`, og `gen_esp32part.py` dekoder den til `backup/partitions_factory.csv`.
4. Skriver SHA-256 til `backup/SHA256SUMS`.

`.gitignore` indeholder `backup/`, `.pio/` og `*.bin`. Fabriksfirmwaren committes ikke. `README.md` beskriver backuppen og gendannelsen: `esptool.py --chip esp32s3 --port PORT write_flash 0 backup/factory_backup.bin`.

- [ ] **Step 4: Sanity-test**

`test/test_sanity/test_main.cpp` med `test_sanity_runs` og `TEST_ASSERT_EQUAL(2, 1 + 1)`.

- [ ] **Step 5: Verificér**

Run: `pio test -e native` → Expected: `1 Tests 0 Failures`.
Run: `pio run -e knob` → Expected: `SUCCESS`.

- [ ] **Step 6: Tag backuppen (på brugerens maskine med boardet i USB)**

Run: `scripts/backup_factory.sh /dev/ttyACM0` (eller den port, boardet har) → Expected: to ens SHA-256, og `backup/partitions_factory.csv` findes. Gem `backup/` uden for repoet.

- [ ] **Step 7: Commit**

```bash
git add platformio.ini partitions.csv scripts/ .gitignore README.md src/main.cpp test/test_sanity/
git commit -m "Projektskelet, partitioner og backup-script"
```

---

### Task 2: Hardware-bring-up og tjeklisten i §12

Kræver det fysiske board. Den kan ikke udføres fra en cloud-session.

**Files:**
- Create: `src/board/pins.h`, `src/bringup/bringup.cpp`
- Modify: `docs/design-v1.md` §12 (afkryds og skriv svar), `platformio.ini` (`memory_type`, hvis det er forkert)

**Interfaces:**
- Produces: `src/board/pins.h` med `constexpr`-værdierne `PIN_LCD_CS, PIN_LCD_SCK, PIN_LCD_D0..D3, PIN_LCD_RST, PIN_BL, PIN_TP_SDA, PIN_TP_SCL, PIN_TP_INT, PIN_TP_RST, PIN_ENC_A, PIN_ENC_B, PIN_HAPTIC_SDA, PIN_HAPTIC_SCL, PIN_BAT_ADC (-1 = findes ikke), PIN_USB_DETECT (-1 = findes ikke)`, `BAT_DIVIDER` (float), `ENC_COUNTS_PER_DETENT`, `TP_I2C_ADDR` (forventet 0x15), `HAPTIC_IS_LRA` (bool), `TP_INT_IS_RTC` og `ENC_IS_RTC` (bool).

- [ ] **Step 1: Find pins**

Kilder, i prioriteret rækkefølge: Waveshares wiki og diagram for ESP32-S3-Knob-Touch-LCD-1.8, og derefter Waveshares Arduino-demo. Krydstjek mod `IngoDuesentrieb/esp32-s3-knob-hardware-explorer` og ESPHome-konfigurationen `nkinnan/Waveshare-ESP32-S3-Knob-Touch-LCD-1.8_and_Guition-K5-Knob-Series-JC3636K518`. Skriv kilden i en kommentar ud for hver pin. Hvis to kilder er uenige, er det diagrammet, der gælder.

- [ ] **Step 2: Bring-up-sketch**

`bringup.cpp` gør følgende:
- Skærm: `Arduino_ESP32QSPI` + `Arduino_ST77916` tegner farvestriber. Hvis billedet er forkert, bruges init-sekvensen fra Waveshares demo.
- Baggrundslys: en LEDC-rampe fra 0 til 100 %.
- Touch: CST816D læses over I2C (registrene 0x02 fingre, 0x03/0x04 X, 0x05/0x06 Y), og koordinaterne skrives på seriel.
- Encoder: ESP32Encoder i half-quad, og antal tællinger pr. fysisk hak skrives ud.
- Haptik: DRV2605L spiller effekt 24, 4, 10, 7, 1, 47 og 12, én pr. tryk på skærmen.
- Batteri: `analogReadMilliVolts(PIN_BAT_ADC) * BAT_DIVIDER` skrives ud hvert sekund.
- USB-detektering skrives ud.

- [ ] **Step 3: Verificér på boardet**

Run: `pio run -e bringup -t upload -t monitor`.
Expected:
- Farvestriberne vises uden forskydning.
- Et tryk i hvert hjørne af den runde skærm giver koordinater, der svarer til (0–359, 0–359) med (180,180) i midten. Hvis akserne er byttet om eller spejlet, korrigeres det i `pins.h` med `TP_SWAP_XY`, `TP_MIRROR_X` og `TP_MIRROR_Y`.
- Et hak på encoderen giver et konstant antal tællinger, som skrives i `ENC_COUNTS_PER_DETENT`.
- De 7 haptiske effekter kan mærkes.
- Batterispændingen ligger mellem 3,3 og 4,2 V med batteri tilsluttet.

> **Udført 2026-12-21.** Resultaterne står i spec §12 og `src/board/pins.h`. Afvigelser fra trinene ovenfor: skærmen bruger en egen esp_lcd-driver i stedet for Arduino_GFX, og encoderen er ikke kvadratur, så ESP32Encoder bruges ikke (puls pr. retning, se `pins.h`). Batterispændingen på batteri alene er stadig ikke målt.

- [ ] **Step 4: Udfyld §12 i `docs/design-v1.md`**

Afkryds hvert punkt og skriv svaret efter det: trykknap på encoderen, batteristik, ADC-pin, USB-detektering, RTC-GPIO'er, LRA/ERM, og hvor lavt baggrundslyset kan dæmpes, før det flimrer. Hvis `PIN_BAT_ADC = -1`, gælder reglen "ingen batteriindikator" (§8). Hvis hverken touch-INT eller encoderen er en RTC-GPIO, droppes dyb dvale (§9), og det noteres.

- [ ] **Step 5: Commit**

```bash
git add src/board/pins.h src/bringup/ docs/design-v1.md platformio.ini
git commit -m "Hardware-bring-up: pins og svar på tjeklisten"
```

---

### Task 3: Spilmodel (`game`)

**Files:**
- Create: `lib/core/game.h`, `lib/core/game.cpp`
- Test: `test/test_game/test_main.cpp`

**Interfaces:**
- Produces (namespace `mtg`):

```cpp
constexpr uint8_t kMaxPlayers = 4;
constexpr int16_t kLifeMin = -99, kLifeMax = 999;   // maks. 3 tegn på skærmen
constexpr uint8_t kCounterMax = 99;                  // poison og commander damage
constexpr uint8_t kPoisonLethal = 10, kCmdLethal = 21, kCmdWarning = 15;
enum class Format : uint8_t { Standard, Commander, Custom };
struct GameConfig { Format format; uint8_t startLife; uint8_t players; };
struct Player { int16_t life; uint8_t poison; uint8_t cmd[kMaxPlayers]; }; // cmd[source]
struct GameState { GameConfig config; Player p[kMaxPlayers]; };
enum class CounterKind : uint8_t { Life, Poison, Commander };
struct Target { CounterKind kind; uint8_t player; uint8_t source; }; // source kun for Commander
struct ApplyResult { int16_t applied; bool hitLimit; bool lifeAlsoChanged; bool becameLethal; };

GameConfig makeConfig(Format f, uint8_t players, uint8_t customLife = 20);
GameState newGame(const GameConfig& c);
bool commanderEnabled(const GameConfig& c);       // format == Commander
bool validTarget(const GameState& g, Target t);
int16_t counterValue(const GameState& g, Target t);
int16_t counterMin(Target t);                     // Life: kLifeMin, ellers 0
int16_t counterMax(Target t);                     // Life: kLifeMax, ellers kCounterMax
ApplyResult apply(GameState& g, Target t, int16_t delta);
bool isLethal(const GameState& g, uint8_t player);
bool cmdWarning(const GameState& g, uint8_t player);
```

- [ ] **Step 1: Skriv de fejlende tests**

```cpp
void test_make_config_start_life() {
  TEST_ASSERT_EQUAL(20, makeConfig(Format::Standard, 2).startLife);
  TEST_ASSERT_EQUAL(40, makeConfig(Format::Commander, 4).startLife);
  TEST_ASSERT_EQUAL(1,  makeConfig(Format::Custom, 2, 0).startLife);    // clamp 1..99
  TEST_ASSERT_EQUAL(99, makeConfig(Format::Custom, 2, 150).startLife);
  TEST_ASSERT_EQUAL(2,  makeConfig(Format::Standard, 1).players);       // clamp 2..4
  TEST_ASSERT_EQUAL(4,  makeConfig(Format::Standard, 7).players);
}
void test_new_game_resets_all() { /* Commander 4p: alle life==40, poison==0, cmd==0 */ }
void test_life_clamps_and_goes_negative() {
  auto g = newGame(makeConfig(Format::Standard, 2));
  TEST_ASSERT_EQUAL(-25, apply(g, {CounterKind::Life,0,0}, -25).applied);
  TEST_ASSERT_EQUAL(-5, g.p[0].life);
  auto r = apply(g, {CounterKind::Life,0,0}, -200);
  TEST_ASSERT_EQUAL(kLifeMin, g.p[0].life); TEST_ASSERT_TRUE(r.hitLimit);
}
void test_poison_floor_zero() { /* apply poison -1 ved 0 → applied 0, hitLimit true */ }
void test_poison_lethal_at_10() { /* 9 → +1: becameLethal true; +1 igen: becameLethal false (allerede dødelig) */ }
void test_commander_damage_also_reduces_life() {
  auto g = newGame(makeConfig(Format::Commander, 4));
  auto r = apply(g, {CounterKind::Commander,0,2}, 3);
  TEST_ASSERT_EQUAL(3, g.p[0].cmd[2]); TEST_ASSERT_EQUAL(37, g.p[0].life);
  TEST_ASSERT_TRUE(r.lifeAlsoChanged);
  apply(g, {CounterKind::Commander,0,2}, -1);                 // rettelse giver liv tilbage
  TEST_ASSERT_EQUAL(2, g.p[0].cmd[2]); TEST_ASSERT_EQUAL(38, g.p[0].life);
}
void test_commander_invalid_targets() {
  // source == player, source >= players, eller format != Commander → applied 0, intet ændret
}
void test_cmd_warning_and_lethal() { /* 14 → false; 15 → cmdWarning; 21 → isLethal */ }
```

- [ ] **Step 2: Run** `pio test -e native -f test_game` → Expected: kompileringsfejl, fordi `game.h` ikke findes.
- [ ] **Step 3: Implementér `game.h/.cpp`** efter Interfaces. `apply` clamper til `[counterMin, counterMax]`, og `applied` er den faktiske ændring. For Commander trækkes `applied` fra livet (som selv clampes). `becameLethal` er en overgang fra ikke-dødelig til dødelig.
- [ ] **Step 4: Run** `pio test -e native -f test_game` → Expected: alle PASS.
- [ ] **Step 5: Commit** `git commit -m "Spilmodel med grænser og commander damage"`

---

### Task 4: Ventende ændring og fortryd-historik

**Files:**
- Create: `lib/core/pending.h/.cpp`, `lib/core/history.h/.cpp`
- Test: `test/test_pending/test_main.cpp`, `test/test_history/test_main.cpp`

**Interfaces:**
- Consumes: `GameState`, `Target` (Task 3).
- Produces:

```cpp
constexpr uint32_t kCommitDelayMs = 2000;
class Pending {
 public:
  void setTarget(Target t);            // nulstiller value; kalderen committer først
  void clearTarget();
  bool hasTarget() const;
  Target target() const;
  void add(int16_t delta, uint32_t nowMs);
  int16_t value() const;
  bool due(uint32_t nowMs) const;      // value()!=0 && now-lastAdd >= kCommitDelayMs
  int16_t take();                      // returnerer value og nulstiller til 0, beholder target
};
constexpr size_t kUndoDepth = 30;
class History {
 public:
  void push(const GameState& g);       // ved fuld buffer smides den ældste væk
  bool pop(GameState& out);            // false hvis tom
  size_t size() const;
  void clear();
};
```

- [ ] **Step 1: Tests**
  - `test_pending_due_after_2000ms`: add(−1, t=1000) og add(−2, t=2500). `due(4499)` er false, `due(4500)` er true, og `take()` == −3.
  - `test_pending_zero_never_due`: add(+1) efterfulgt af add(−1) → `due(10000)` er false.
  - `test_pending_wraparound`: add ved `0xFFFFFF00`, og `due(0xFFFFFF00 + 2000)` er true.
  - `test_history_lifo`: push A, push B, og så pop → B, pop → A, pop → false.
  - `test_history_caps_at_30`: push 31 forskellige spil (life = i). `size()` == 30, og den sidste pop giver life == 1.
- [ ] **Step 2: Run** `pio test -e native -f test_pending -f test_history` → FAIL.
- [ ] **Step 3: Implementér.** `History` er en fast ringbuffer på `GameState[kUndoDepth]` uden heap.
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `git commit -m "Ventende ændring og fortryd-historik"`

---

### Task 5: Geometri og touch-gestures

**Files:**
- Create: `lib/core/geometry.h/.cpp`, `lib/core/input.h/.cpp`
- Test: `test/test_geometry/test_main.cpp`, `test/test_input/test_main.cpp`

**Interfaces:**
- Produces:

```cpp
constexpr int16_t kCenterXY = 180, kCenterZoneR = 65;
constexpr int8_t kHitCenter = -1;
// Vinkler i grader, 0 = bunden (kl. 6), voksende med uret på skærmen. Sæde 0 sidder i bunden.
int16_t seatAngleDeg(uint8_t seat, uint8_t players);                   // seat*360/players
int8_t ringHitTest(int16_t x, int16_t y, uint8_t count, int16_t offsetDeg); // kHitCenter eller 0..count-1
int8_t hitTest(int16_t x, int16_t y, uint8_t players);                 // = ringHitTest(x,y,players,0)
bool inCenterZone(int16_t x, int16_t y);

constexpr uint32_t kLongPressMs = 600, kCenterHoldMs = 2000, kHoldTickMs = 500;
constexpr int16_t kMoveTolerancePx = 20;
enum class GestureType : uint8_t { None, Tap, LongPress, HoldTick, CenterHold };
struct Gesture { GestureType type; int16_t x, y; };
class GestureDetector {
 public:
  Gesture update(bool pressed, int16_t x, int16_t y, uint32_t nowMs);
  void swallowUntilRelease();        // bruges når et tryk har vækket skærmen
};
```

Vinklen beregnes som `atan2(-(x-180), (y-180))` i grader og normaliseres til 0–359. Sektoren er `((angle - offset + 360 + 180/count) % 360) / (360/count)`. Punkter uden for r = 180 regnes til nærmeste sektor.

Gesture-regler:
- `Tap` udløses ved slip efter mindre end 600 ms og en bevægelse på højst 20 px.
- `LongPress` udløses én gang ved 600 ms, mens fingeren holdes, men kun uden for midterzonen.
- I midterzonen: `HoldTick` ved 500/1000/1500 ms og `CenterHold` én gang ved 2000 ms. Slip i midten mellem 600 og 2000 ms giver `None`.
- En bevægelse på mere end 20 px annullerer alt, indtil fingeren slippes.

- [ ] **Step 1: Tests**

```cpp
void test_hit_4p() {
  TEST_ASSERT_EQUAL(0, hitTest(180, 340, 4)); TEST_ASSERT_EQUAL(1, hitTest(20, 180, 4));
  TEST_ASSERT_EQUAL(2, hitTest(180, 20, 4));  TEST_ASSERT_EQUAL(3, hitTest(340, 180, 4));
  TEST_ASSERT_EQUAL(kHitCenter, hitTest(180, 180, 4));
  TEST_ASSERT_EQUAL(kHitCenter, hitTest(180+64, 180, 4));
}
void test_hit_2p_3p() {
  TEST_ASSERT_EQUAL(1, hitTest(180, 20, 2)); TEST_ASSERT_EQUAL(0, hitTest(180, 340, 3));
  TEST_ASSERT_EQUAL(1, hitTest(76, 120, 3)); // 120° fra bunden med uret
}
void test_ring_offset() { TEST_ASSERT_EQUAL(0, ringHitTest(20, 180, 3, 90)); } // tæller 0 vender mod sæde i venstre side
void test_seat_angles() { TEST_ASSERT_EQUAL(270, seatAngleDeg(3, 4)); TEST_ASSERT_EQUAL(240, seatAngleDeg(2, 3)); }
void test_outside_circle_maps_to_nearest() { TEST_ASSERT_EQUAL(0, hitTest(185, 359, 4)); }
void test_tap() { /* tryk t=0 ved (180,330), slip t=200 → Tap */ }
void test_jitter_within_tolerance_is_tap() { /* flyt 15 px → stadig Tap */ }
void test_move_cancels() { /* flyt 30 px → None ved slip */ }
void test_long_press_once_outside_center() { /* LongPress ved t=600, None ved t=700, None ved slip */ }
void test_center_hold_sequence() { /* HoldTick 500, 1000, 1500, CenterHold 2000, intet ved 2500 */ }
void test_center_short_tap() { /* slip i midten t=300 → Tap */ }
void test_center_release_early_is_none() { /* slip t=1200 → None */ }
void test_swallow_until_release() { /* swallow og tryk holdt i 3000 ms → kun None; næste tryk virker normalt */ }
```

- [ ] **Step 2: Run** `pio test -e native -f test_geometry -f test_input` → FAIL.
- [ ] **Step 3: Implementér** efter reglerne ovenfor.
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `git commit -m "Sektor-hittest og touch-gestures"`

---

### Task 6: Gemning (encode/decode, CRC og throttling)

**Files:**
- Create: `lib/core/persist.h/.cpp`
- Test: `test/test_persist/test_main.cpp`

**Interfaces:**
- Consumes: `GameConfig`, `GameState`, `makeConfig` (Task 3).
- Produces:

```cpp
constexpr uint16_t kSchemaVersion = 1;
constexpr uint8_t kBrightnessSteps = 5, kDefaultBrightnessStep = 2;
uint8_t brightnessPercent(uint8_t step);           // 20*(step+1)
struct Settings { uint8_t brightnessStep; bool haptics; };
struct SavedData { Settings settings; GameConfig lastConfig; bool hasGame; GameState game; };
SavedData defaultSaved();                          // {2, true}, makeConfig(Commander, 4), hasGame=false
constexpr size_t kEncodedMax = 64;
size_t encode(const SavedData& d, uint8_t* buf, size_t cap);   // 0 hvis cap er for lille
bool decode(const uint8_t* buf, size_t len, SavedData& out);   // false → out uændret
uint32_t crc32(const uint8_t* data, size_t len);              // IEEE 802.3, poly 0xEDB88320
constexpr uint32_t kMinSaveIntervalMs = 5000;
class SaveThrottle {
 public:
  void markDirty(uint32_t nowMs);
  void forceNow();
  bool due(uint32_t nowMs) const;   // dirty && (forced || aldrig gemt || now-lastSave >= 5000)
  void saved(uint32_t nowMs);
};
```

Bytelayout, little-endian, felt for felt og aldrig `memcpy` af structs:
`u16 version | u8 brightnessStep | u8 haptics | u8 format | u8 startLife | u8 players | u8 hasGame | game.config (3×u8) | 4 × (i16 life | u8 poison | 4×u8 cmd) | u32 crc32(alle foregående bytes)`.

`decode` validerer, at værdierne ligger inden for gyldige intervaller (format ≤ 2, players 2–4, startLife 1–99, brightnessStep ≤ 4, life inden for [kLifeMin, kLifeMax], tællere ≤ 99).

- [ ] **Step 1: Tests**
  - `test_crc32_known_vector`: `crc32("123456789", 9)` == `0xCBF43926`.
  - `test_roundtrip`: et Commander-spil med 3 spillere og ændrede værdier, inkl. negativt liv, giver identiske felter efter encode og decode.
  - `test_decode_rejects_bad_crc`: én flippet byte → false.
  - `test_decode_rejects_truncated`: len − 1 → false.
  - `test_decode_rejects_unknown_version`: version 2 med korrekt CRC → false.
  - `test_decode_rejects_out_of_range`: players = 5 med korrekt CRC → false.
  - `test_throttle`: markDirty(0) → due(0) er true (aldrig gemt). saved(0), markDirty(1000) → due(4999) er false og due(5000) er true. forceNow() → due straks.
- [ ] **Step 2: Run** `pio test -e native -f test_persist` → FAIL.
- [ ] **Step 3: Implementér.**
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `git commit -m "Gemning med skemaversion, CRC og throttling"`

---

### Task 7: Strøm: dæmpning, dvale og batteri

**Files:**
- Create: `lib/core/power.h/.cpp`
- Test: `test/test_power/test_main.cpp`

**Interfaces:**
- Produces:

```cpp
constexpr uint32_t kDimAfterMs = 180000, kSleepAfterMs = 900000, kDeepAfterSleepMs = 3600000;
constexpr uint32_t kWakeGraceMs = 500;
constexpr uint8_t kDimmedPercent = 30;
enum class PowerState : uint8_t { Active, Dimmed, Sleep, DeepSleep };
class PowerManager {
 public:
  explicit PowerManager(uint32_t nowMs);
  bool onInput(uint32_t nowMs);              // true = inputtet forbruges (det vækkede, eller er inden for grace)
  PowerState update(uint32_t nowMs, bool onUsb);
  PowerState state() const;
  uint8_t backlightPercent(uint8_t userPercent) const; // Active: user, Dimmed: min(user,30), ellers 0
};
int8_t lipoPercent(uint16_t millivolts);     // stykvis lineær, se nedenfor
enum class BatteryEvent : uint8_t { None, Warn15, Critical5 };
class BatteryMonitor {
 public:
  BatteryEvent update(int8_t percent, bool charging); // percent -1 = ukendt → altid None
  int8_t percent() const;
  bool charging() const;
  bool showArc() const;                      // kendt && <20
  bool arcRed() const;                       // kendt && <=15
  bool showChargeBanner() const;             // kendt && <=5 && !charging
};
```

`lipoPercent` interpolerer lineært mellem (mV, %): (4200,100), (4100,90), (4000,80), (3900,65), (3800,50), (3700,30), (3600,15), (3500,5), (3300,0). Værdier uden for intervallet clampes.

Hændelser: `Warn15` udløses én gang ved den første måling ≤ 15, og `Critical5` én gang ved den første måling ≤ 5. Begge genaktiveres, når `charging` er true, eller når niveauet er ≥ 20.

- [ ] **Step 1: Tests**
  - `test_dim_after_3min`: `update(179999)` → Active, `update(180000)` → Dimmed.
  - `test_sleep_only_on_battery`: idle i 900000 ms med `onUsb = true` → Dimmed. Med `onUsb = false` → Sleep.
  - `test_deep_sleep_60min_after_sleep`: Sleep ved t = 900000, og DeepSleep ved t = 900000 + 3600000.
  - `test_input_when_active_not_consumed`: `onInput` i Active → false.
  - `test_wake_grace_consumes_input`: i Dimmed giver `onInput(t)` true og state Active. `onInput(t + 499)` → true, og `onInput(t + 500)` → false.
  - `test_backlight_percent`: Active med user 80 → 80. Dimmed → 30. Dimmed med user 20 → 20. Sleep → 0.
  - `test_lipo_percent`: 4200 → 100, 3800 → 50, 3750 → 40, 3000 → 0, 4300 → 100.
  - `test_battery_events_once_and_rearm`: 16 → None, 15 → Warn15, 14 → None, 5 → Critical5, 4 → None. charging=true og så 15 (ikke charging) → Warn15 igen.
  - `test_battery_unknown`: −1 → None og `showArc()` er false.
- [ ] **Step 2: Run** `pio test -e native -f test_power` → FAIL.
- [ ] **Step 3: Implementér.**
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `git commit -m "Strømtilstande og batteriovervågning"`

---

### Task 8: Haptisk mapping

**Files:**
- Create: `lib/core/haptic_map.h/.cpp`
- Test: `test/test_haptic_map/test_main.cpp`

**Interfaces:**
- Produces:

```cpp
enum class HapticEvent : uint8_t { Tick, Select, Double, Bump, Confirm, Lethal, Warn };
uint8_t effectId(HapticEvent e);          // 24, 4, 10, 7, 1, 47, 12
uint16_t durationHintMs(HapticEvent e);   // Lethal: 400, ellers 0 (= én ROM-effekt)
bool shouldPlay(HapticEvent e, bool enabled, bool driverBusy); // !enabled → false; Tick && busy → false; ellers true
```

- [ ] **Step 1: Tests:** `test_effect_ids` (alle 7 værdier fra Global Constraints), `test_disabled_plays_nothing`, `test_tick_dropped_when_busy`, `test_select_plays_when_busy`.
- [ ] **Step 2: Run** `pio test -e native -f test_haptic_map` → FAIL.
- [ ] **Step 3: Implementér.**
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `git commit -m "Haptisk mapping"`

---

### Task 9: App, del 1: bord- og detaljevisning

**Files:**
- Create: `lib/core/app.h`, `lib/core/app.cpp`
- Test: `test/test_app_play/test_main.cpp`

**Interfaces:**
- Consumes: Task 3–8.
- Produces (Task 10 udvider den samme klasse):

```cpp
enum class Screen : uint8_t { Boot, Setup, Table, Detail, Menu };
struct Effects {
  HapticEvent haptics[4]; uint8_t hapticCount = 0;
  bool redraw = false, saveDirty = false, saveNow = false;
  void haptic(HapticEvent e);             // tilføjer hvis der er plads; dropper en Tick, hvis der allerede er en
};
constexpr uint32_t kDetailTimeoutMs = 5000;
class App {
 public:
  App(const SavedData& loaded, uint32_t nowMs);   // hasGame → Boot, ellers Setup
  Effects onTap(int16_t x, int16_t y, uint32_t nowMs);
  Effects onLongPress(int16_t x, int16_t y, uint32_t nowMs);
  Effects onHoldTick(uint32_t nowMs);
  Effects onCenterHold(uint32_t nowMs);
  Effects onEncoder(int16_t detents, uint32_t nowMs);
  Effects onTimer(uint32_t nowMs);               // commit efter 2 s, detaljevisningens timeout, vinduer
  Effects flush(uint32_t nowMs);                 // commit af ventende ændring + saveNow (før dæmpning/dyb dvale)
  Effects undo(uint32_t nowMs);
  // view model
  Screen screen() const;
  const GameState& game() const;
  int8_t selectedSeat() const;                   // -1 = ingen
  const Pending& pending() const;
  uint8_t detailSeat() const;
  uint8_t detailCounterCount() const;            // 1 + (Commander ? players-1 : 0)
  uint8_t detailCounter() const;
  Target detailTarget(uint8_t counterIdx) const; // 0 = Poison; i≥1 = Commander fra source (detailSeat+i)%players
  SavedData toSaved() const;
  // til test: start et spil direkte
  void startGameForTest(const GameConfig& c, uint32_t nowMs);
};
```

Adfærd i bordvisningen (§4.1):
- Tap på en sektor: commit ventende ændring, sæt `selectedSeat`, `pending.setTarget({Life, seat})`, haptik `Select` og redraw.
- Tap i midten: ingenting, med mindre vinduet til at fortryde nyt spil er åbent (Task 10).
- Encoder uden valgt sæde: ignoreres.
- Encoder med valgt sæde: Hvert hak lægges til, så længe `counterValue + pending + 1·retning` ligger inden for `[counterMin, counterMax]`. Ved grænsen stoppes der, og haptikken er `Bump`. Ellers er haptikken `Tick` (højst én pr. kald).
- Commit: `history.push(game)`, `apply`, `saveDirty`. Hvis `lifeAlsoChanged` → `Double`, og hvis `becameLethal` → `Lethal`.

Detaljevisning (§4.2):
- `onLongPress` på en sektor i bordvisningen: commit, Screen Detail med `detailSeat` og tæller 0 valgt, haptik `Select`.
- I detaljevisningen: tap på ringen (`ringHitTest(x,y,detailCounterCount(),seatAngleDeg(detailSeat,players))`) vælger tælleren. Tap i midten: commit og tilbage til bordvisningen.
- Encoder ændrer den valgte tæller med samme mekanik som liv.
- 5000 ms uden input: commit og tilbage til bordvisningen.

Fortryd: Hvis der er en ventende ændring, kasseres den. Ellers `history.pop`. Haptik `Bump`, hvis der skete noget.

- [ ] **Step 1: Tests** (`startGameForTest(makeConfig(Commander,4), 0)` i `setUp`)

```cpp
void test_tap_selects_seat()            { /* onTap(180,340) → selectedSeat 0, haptik Select */ }
void test_encoder_without_selection_ignored() { /* liv uændret, ingen haptik */ }
void test_encoder_then_commit_after_2s() {
  // vælg 0; onEncoder(-3, 100) → pending -3, liv stadig 40; onTimer(2099) → 40; onTimer(2100) → 37, saveDirty
}
void test_switch_target_commits_pending_first() {
  // vælg 0, encoder -2, tap sæde 1 → p[0].life==38, pending på sæde 1 ==0
}
void test_encoder_burst_clamps_at_floor() {
  // detaljevisning sæde 0, tæller poison (0); onEncoder(-5) → pending 0, haptik Bump; onEncoder(+12) → pending 12, én Tick
}
void test_commander_damage_double_haptic() {
  // detaljevisning sæde 0, tæller 1 (source 1), +3, commit → life 37, cmd[1]==3, haptik Double
}
void test_lethal_haptic_on_poison_10()  { /* poison +10 og commit → haptik Lethal */ }
void test_detail_timeout_5s()           { /* sidste input t=1000 → onTimer(5999) Detail, onTimer(6000) Table */ }
void test_detail_counter_count()        { /* Commander 4p → 4; Standard 2p → 1 */ }
void test_detail_target_sources()       { /* detailSeat 2, 4p: tæller 1 → source 3, tæller 3 → source 1 */ }
void test_undo_discards_pending_then_pops() {
  // -2 commit (38), -1 pending → undo → pending 0, liv 38; undo → 40; undo → ingen ændring, ingen haptik
}
void test_undo_history_depth_30()       { /* 31 commits → 30 undo virker, nummer 31 ikke */ }
void test_flush_commits_and_saves_now() { /* pending -1 → flush → liv 39, saveNow */ }
```

- [ ] **Step 2: Run** `pio test -e native -f test_app_play` → FAIL.
- [ ] **Step 3: Implementér** bord- og detaljedelen af `App`. Boot/Setup/Menu kan være stubbe, som Task 10 udfylder.
- [ ] **Step 4: Run** → PASS.
- [ ] **Step 5: Commit** `git commit -m "App: bord- og detaljevisning med commit og fortryd"`

---

### Task 10: App, del 2: opstart, opsætning, menu og nyt spil

**Files:**
- Modify: `lib/core/app.h`, `lib/core/app.cpp`
- Test: `test/test_app_menu/test_main.cpp`

**Interfaces:**
- Consumes: `App` (Task 9).
- Produces (tilføjes til `App`):

```cpp
enum class SetupStep : uint8_t { SameAsLast, Format, CustomLife, Players };
enum class MenuItem : uint8_t { Undo, NewGame, NewSetup, Brightness, Haptics, Close };
constexpr uint32_t kNewGameUndoMs = 10000, kMenuTimeoutMs = 10000;
bool bootContinueSelected() const;
SetupStep setupStep() const;
bool setupSameSelected() const;      // i SameAsLast-trinnet: true = "Same as last", false = "Change"
GameConfig draftConfig() const;
MenuItem menuItem() const;
bool adjustingBrightness() const;
bool newGameUndoVisible(uint32_t nowMs) const;
const Settings& settings() const;
```

Adfærd:
- **Boot** (§7): encoderen skifter mellem `Continue` (standard) og `New game`. Tap hvor som helst bekræfter. `Continue` går til bordvisningen med det indlæste spil, og `New game` går til Setup.
- **Setup** (§5): `SameAsLast` (encoderen skifter, og standard er Same) og så tap.
  - Same → start med `lastConfig`.
  - Change → `Format` (encoderen går gennem Standard/Commander/Custom uden wrap, startende fra `lastConfig.format`) og så tap.
  - Custom → `CustomLife` (1–99, starter på `lastConfig.startLife` hvis Custom, ellers 20), tap → `Players` (2–4, starter på `lastConfig.players`), tap → start.
- **Start af et spil** (fra Setup eller `New game`): Hvis der allerede var et spil, `history.push(game)` og åbn vinduet til at fortryde nyt spil i 10000 ms. Derefter `game = newGame(cfg)`, `lastConfig = cfg`, `selectedSeat = -1`, ryd den ventende ændring, Screen Table og `saveNow`.
- **Fortryd nyt spil:** Tap i midten, mens `newGameUndoVisible` er true, kalder `undo` (pop af det gamle spil) og lukker vinduet.
- **Menu** (§6): `onCenterHold` i bordvisningen eller detaljevisningen committer, åbner menuen med `Undo` valgt og giver haptik `Confirm`. `onHoldTick` i bordvisningen eller detaljevisningen giver haptik `Tick` og redraw (ringen fyldes).
  - Encoderen flytter mellem punkterne uden wrap. Tap hvor som helst bekræfter.
  - `Undo` → undo og tilbage til bordvisningen. `New game` → start med `game.config`. `New setup` → Setup. `Close` → bordvisningen.
  - `Brightness` → justeringstilstand: encoderen ændrer `brightnessStep` 0–4 med det samme, tap afslutter og giver `saveNow`.
  - `Haptics` slår til eller fra og giver `saveNow`. Effekter returneres stadig; filtreringen sker i `shouldPlay`.
  - Menuen lukker selv efter 10000 ms uden input, så bordet ikke bliver skjult af en menu, der er åbnet ved et uheld.

- [ ] **Step 1: Tests**
  - `test_boot_when_saved_game`: `App(saved med hasGame)` → Boot, og `bootContinueSelected()` er true. Tap → Table med det gemte liv.
  - `test_setup_when_no_game`: `App(defaultSaved())` → Setup / SameAsLast.
  - `test_setup_same_as_last_one_tap`: tap → Table, `game.config` == `lastConfig`, og saveNow.
  - `test_setup_custom_flow`: encoder +1 (Change), tap, encoder +1 (Custom fra Commander), tap, encoder −5 (life 15), tap, encoder −1 (3 spillere fra 4), tap → Table, startLife 15, 3 spillere.
  - `test_center_hold_opens_menu_and_commits`: pending −2 og `onCenterHold` → liv 38, Menu, `Undo` valgt, haptik Confirm.
  - `test_menu_new_game_undo_window`: Menu → New game → alle liv 40. `newGameUndoVisible(t + 9999)` er true. Tap i midten → det gamle spil er tilbage. Efter `t + 10000` gør tap i midten ingenting.
  - `test_menu_brightness_live`: Brightness, encoder +1 → `settings().brightnessStep` == 3 med det samme. Tap → saveNow.
  - `test_menu_haptics_toggle`: toggle → `settings().haptics` er false og saveNow.
  - `test_menu_timeout_10s`: Menu åbnet ved t → `onTimer(t + 10000)` → Table.
  - `test_new_setup_fewer_players_clears_selection`: 4 spillere med sæde 3 valgt → New setup → 2 spillere → `selectedSeat() == -1`. Encoderen ændrer intet. Tap på sæde 1 virker. `detailTarget` giver kun source 0/1.
  - `test_to_saved_roundtrip`: `decode(encode(app.toSaved()))` giver de samme liv og indstillinger.
- [ ] **Step 2: Run** `pio test -e native -f test_app_menu` → FAIL.
- [ ] **Step 3: Implementér.**
- [ ] **Step 4: Run** `pio test -e native` (alle) → PASS.
- [ ] **Step 5: Commit** `git commit -m "App: opstart, opsætning, menu og fortryd af nyt spil"`

---

### Task 11: Hardware-adaptere

Kræver det fysiske board til verifikation.

**Files:**
- Create: `src/hw/display.h/.cpp`, `touch.h/.cpp`, `encoder.h/.cpp`, `haptics.h/.cpp`, `backlight.h/.cpp`, `battery.h/.cpp`, `store.h/.cpp`, `sleep.h/.cpp`

**Interfaces:**
- Consumes: `src/board/pins.h` (Task 2), `SavedData`/`encode`/`decode` (Task 6), `HapticEvent`/`effectId`/`shouldPlay` (Task 8).
- Produces:

```cpp
namespace hw {
bool displayBegin();                  // hw::lcdBegin/lcdBlit (src/hw/lcd_qspi.*) + LVGL 9: draw buffers i PSRAM (2 × 360×40 px), flush-callback
void displayOff(); void displayOn();
bool touchBegin(); bool touchRead(int16_t& x, int16_t& y); // true = trykket; anvender TP_SWAP/MIRROR fra pins.h
void encoderBegin(); int16_t encoderTakeDetents();  // puls pr. retning (A=+1, B=-1), esp_timer hvert ENC_POLL_US; samme logik som src/bringup/bringup.cpp
bool hapticsBegin(); void hapticsPlay(mtg::HapticEvent e, bool enabled); bool hapticsBusy();
void backlightBegin(); void backlightSet(uint8_t percent);
bool batteryAvailable(); int8_t batteryPercent(); bool usbPowered(); bool charging();
bool storeLoad(mtg::SavedData& out);  // Preferences "mtg", nøgle "state"; false → defaultSaved()
bool storeSave(const mtg::SavedData& d);
void lightSleepEnter(); void lightSleepExit();     // displayOff + CPU 80 MHz / tilbage til 240 MHz
[[noreturn]] void deepSleepEnter();                // ext1 på TP_INT/ENC (hvis RTC) → esp_deep_sleep_start()
}
```

- `hapticsBegin` vælger `selectLibrary(HAPTIC_IS_LRA ? 6 : 1)` og `useLRA()`/`useERM()`.
- `hapticsPlay(Lethal)` sætter effekt 47 i sekvens-slots, indtil der er ca. 400 ms, og antallet kalibreres på boardet.
- `hapticsBusy()` læser GO-bitten.
- `batteryPercent` er gennemsnittet af 8 målinger → `lipoPercent`, og giver −1 hvis `PIN_BAT_ADC == -1`.

> **Implementeret 2026-12-21.** Afvigelser: alle adaptere deler én header, `src/hw/hw.h`, med `.cpp`-filerne `display`, `touch`, `encoder`, `haptics`, `power_io` (baggrundslys og strøm), `store` og `sleep`. `include/lv_conf.h` er oprettet her (opgave 12 udvider den), og `-DLV_KCONFIG_IGNORE` er nødvendig, ellers fejler LVGL's assembly-filer. Verifikationen sker med env `hwtest` (`src/hwtest/hwtest.cpp`) i stedet for en midlertidig `main.cpp`. `src/main.cpp` er en pladsholder til opgave 13. Uden ladestatus-pin gælder: USB = skinne over 4,5 V, og `charging()` = `usbPowered()`.

- [x] **Step 1: Implementér adapterne.** De er tynde wrappers uden logik. Al beslutningslogik ligger i `lib/core`.
- [x] **Step 2: Byg** `pio run -e knob` → Expected: SUCCESS.
- [x] **Step 3: Verificér på boardet** med en midlertidig `main.cpp`, der gemmer og indlæser `SavedData` med liv 37, genstarter, og skriver det ud: `37` efter genstart. Alle 7 haptiske hændelser kan mærkes, og Lethal varer ca. 400 ms. `backlightSet(30)` kan læses uden flimmer.
> **Verificeret på boardet 2026-12-21** med env `hwtest`: LVGL-tekst skarp, liv 37 overlever genstart, knap og lysstyrke (30 % læsbar), alle 7 haptiske hændelser inkl. Lethal, USB registreres, og deep sleep vækkes af både knap og touch.

- [x] **Step 4: Commit** `git commit -m "Hardware-adaptere"`

---

### Task 12: UI (LVGL-visninger, tema og fonte)

**Files:**
- Create: `tools/fonts/gen_fonts.sh`, `src/ui/fonts/num_110.c`, `num_90.c`, `num_72.c`, `src/ui/fonts/OFL.txt`, `src/ui/theme.h`, `src/ui/strings.h`, `src/ui/ui.h/.cpp`, `table_view.*`, `detail_view.*`, `menu_view.*`, `setup_view.*`, `boot_view.*`, `assets/poison.png` + genereret `src/ui/img_poison.c`, `include/lv_conf.h`

**Interfaces:**
- Consumes: `App` view model (Task 9–10), `BatteryMonitor` (Task 7), `seatAngleDeg` (Task 5).
- Produces: `void ui::begin(); void ui::render(const mtg::App& app, const mtg::BatteryMonitor& bat, uint32_t nowMs, uint8_t holdTicks);`

> **Implementeret 2026-12-21.** Afvigelser: en ekstra cifferfont `num_48` til ventende ændringer og livet i detaljevisningen. Poison-ikonet tegnes af `tools/icons/gen_poison_icon.py` (A8-maske) i stedet for en PNG. Visningerne ligger i `table_view.cpp`, `detail_view.cpp` og `list_view.cpp` (Boot, Setup og Menu deler én liste) med fælles hjælpere i `ui_internal.h`. `render` sammenligner en nøgle over hele view-modellen og opdaterer kun ved ændringer. Den ventende ændring står ved siden af tallet. `App::lastConfig()` er tilføjet til "Same as last". Env `uisnap` tegner skærmbillederne på computeren (`docs/ui/snapshots-v1.png`). Ikke prøvet på boardet endnu: det sker i opgave 13.

- [x] **Step 1: Fonte.** `gen_fonts.sh` henter `BarlowCondensed-Bold.ttf` fra `raw.githubusercontent.com/google/fonts/main/ofl/barlowcondensed/` og kører `npx lv_font_conv --bpp 4 --format lvgl --range 0x30-0x39,0x2D,0x2B,0x2212 --size {110,90,72}`. De genererede `.c`-filer og OFL-licensen committes. Menuer og etiketter bruger LVGL's Montserrat 20 og 24 (`lv_conf.h`).
- [x] **Step 2: `theme.h`** indeholder pladsfarverne og `#8B0000` fra Global Constraints. Sektorbaggrunden er `lv_color_mix(seat, black, 51)` (ca. 20 %), og en sektor, der ikke er valgt, er `lv_color_mix(seat, black, 31)`.
- [x] **Step 3: Visninger**, opbygget én gang og opdateret i `render` (ingen genskabelse pr. frame):
  - **Bord:** én `lv_arc` pr. sæde (radius 65–180, baggrund i tone eller `#8B0000` ved dødelig tilstand). Kant i fuld farve (8 px yderst) på det valgte sæde. Containeren med liv roteres med `lv_obj_set_style_transform_rotation(seatAngleDeg × 10)` om sit centrum. Fontstørrelsen vælges efter antal spillere (110/90/72). Den ventende ændring står i pladsfarven. Poison-ikon og tal vises, når poison > 0. `LV_SYMBOL_WARNING` vises ved `cmdWarning`.
  - **Midterzonen:** formatet (`Standard`/`Commander`/`Custom`), batteribuen (`showArc`, rød ved `arcRed`), et lyn ved opladning, `Charge`-banneret, `Undo` i vinduet efter nyt spil og holde-ringen (`holdTicks`/4).
  - **Detalje:** hele visningen roteres mod `detailSeat`. Tællerne står på ringen (poison og commander-pladser i kildens farve), og livet står lille i midten.
  - **Menu, Setup og Boot:** én liste med det valgte punkt fremhævet, roteret mod sæde 0. Brightness viser trin 1–5.
- [x] **Step 4: Byg** `pio run -e knob` → SUCCESS.
- [x] **Step 5: Commit** `git commit -m "UI: visninger, tema og fonte"`

---

### Task 13: Integration (`main.cpp`) og accepttest på enheden

**Files:**
- Modify: `src/main.cpp`
- Create: `docs/acceptance-v1.md`

**Interfaces:**
- Consumes: alt ovenfor.

- [x] **Step 1: `setup()`:** `hw::*Begin()`, `storeLoad` (eller `defaultSaved()`), `App app(saved, millis())`, `PowerManager`, `ui::begin()`, og `backlightSet(brightnessPercent(step))`. Wi-Fi og BT initialiseres ikke.
- [x] **Step 2: `loop()`** i denne rækkefølge:
  1. Læs touch og encoder.
  2. Hvis der er input, og `power.onInput(now)` er true: ved touch → `gestures.swallowUntilRelease()`, og encoder-hak kasseres. Hvis der var dvale → `lightSleepExit()`.
  3. Ellers: gesture → `app.on*`, og encoder → `app.onEncoder`.
  4. `app.onTimer(now)`.
  5. Udfør `Effects`: `hapticsPlay(haptics[0])`, kun den vigtigste hændelse (se kontrakten i `app.h`), `throttle.markDirty`/`forceNow`, redraw. Ringen ved hold i midten tegnes ud fra `gestures.holdTicks()`.
  6. `power.update(now, usbPowered())`: ved enhver overgang væk fra Active → `app.flush`. Ved Sleep → `lightSleepEnter()`. Ved DeepSleep → `app.flush`, `storeSave(app.toSaved())` og `deepSleepEnter()`. Læs `power.state()` før `onInput()` i trin 2, så det kan afgøres, om `lightSleepExit()` skal kaldes.
  7. Hvert 10. sekund: `bat.update(batteryPercent(), charging())`. Ved `Warn15` → `hapticsPlay(Warn, app.settings().haptics)`. Ved `Critical5` → `app.flush(now)` og `throttle.forceNow()`.
  8. Hvis `throttle.due(now)` → `storeSave` og `throttle.saved(now)`.
  9. `backlightSet(power.backlightPercent(brightnessPercent(step)))`, og `ui::render` + `lv_timer_handler()`, undtagen i Sleep.
- [x] **Step 3: `docs/acceptance-v1.md`** er en tjekliste med én linje pr. punkt i specen §3–§11, hver formuleret som en handling og det forventede resultat. Fx: "Commander 4p, langt tryk på sæde 0, vælg commander fra sæde 1, drej +3, vent 2 s → cmd 3, liv 37, dobbeltklik mærkes". Tilføj Review Focus 1–5 som separate linjer.
> **Første kørsel på boardet 2026-12-21:** firmwaren starter, visningerne vises, og tallene følger med ved hurtig drejning. Den fulde gennemgang af `docs/acceptance-v1.md` mangler.

- [ ] **Step 4: Verificér på boardet:** `pio run -e knob -t upload`. Gå hele `acceptance-v1.md` igennem, og afkryds hver linje. Træk strømmen midt i et spil, sæt den i igen → `Continue` → samme liv (højst 5 s tabt).
- [x] **Step 5: Run** `pio test -e native` → Expected: alle tests PASS.
- [ ] **Step 6: Commit** `git commit -m "Integration og accepttest v1"`
