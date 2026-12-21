// Hardware-bring-up (opgave 2): ét program, der tester skærm, baggrundslys,
// touch, encoder, haptik og spændingsmåling. Output på USB-seriel, 115200.
//
// Betjening:
//   - Drej knappen: baggrundslys op/ned 5 % pr. hak. Encoder-tællingen skrives ud.
//   - Kort tryk på skærmen: tegner en prik og spiller næste haptiske effekt.
//   - Langt tryk (>1 s): skifter mellem LRA- og ERM-tilstand og rydder prikkerne.
#include <Adafruit_DRV2605.h>
#include <Arduino.h>
#include <Wire.h>
#include <esp_chip_info.h>
#include <esp_timer.h>

#include "board/pins.h"
#include "hw/lcd_qspi.h"

namespace {

// ---- Encoder: puls pr. retning, som Waveshares bidi_switch_knob ----------
// Knappen er ikke en kvadratur-encoder: et hak med uret giver en lav puls på A,
// et hak mod uret en lav puls på B. Begge linjer aflæses hvert 3. ms, og en puls
// tælles, når linjen går høj igen efter at have været stabilt lav i 2 aflæsninger.
volatile int32_t encCount = 0;
esp_timer_handle_t encTimer = nullptr;

struct EncChannel {
  int pin;
  int8_t delta;
  uint8_t prev;
  uint8_t lowTicks;
};
EncChannel encCh[2] = {{PIN_ENC_A, +1, 1, 0}, {PIN_ENC_B, -1, 1, 0}};

void pollEncoder(void*) {
  for (EncChannel& c : encCh) {
    const uint8_t level = static_cast<uint8_t>(digitalRead(c.pin));
    if (level == 0) {
      c.lowTicks = (c.prev == 0 && c.lowTicks < 255) ? c.lowTicks + 1 : 0;
    } else {
      if (c.prev == 0 && c.lowTicks + 1 >= ENC_DEBOUNCE_TICKS) encCount += c.delta;
      c.lowTicks = 0;
    }
    c.prev = level;
  }
}

volatile uint32_t tpIntEdges = 0;
void IRAM_ATTR onTouchInt() { tpIntEdges = tpIntEdges + 1; }

// ---- Haptik ---------------------------------------------------------------
Adafruit_DRV2605 drv;
bool hapticOk = false;
bool lraMode = HAPTIC_IS_LRA;
struct Effect {
  uint8_t id;
  const char* name;
};
const Effect kEffects[] = {{24, "Tick (Sharp Tick)"}, {4, "Select (Sharp Click)"},
                           {10, "Double (Double Click)"}, {7, "Bump (Soft Bump)"},
                           {1, "Confirm (Strong Click)"}, {47, "Lethal (Buzz)"},
                           {12, "Warn (Triple Click)"}};
size_t nextEffect = 0;

void applyHapticMode() {
  if (!hapticOk) return;
  if (lraMode) {
    drv.useLRA();
    drv.selectLibrary(6);
  } else {
    drv.useERM();
    drv.selectLibrary(1);
  }
  drv.setMode(DRV2605_MODE_INTTRIG);
  Serial.printf("[haptik] tilstand: %s (bibliotek %d)\n", lraMode ? "LRA" : "ERM", lraMode ? 6 : 1);
}

void playNextEffect() {
  if (!hapticOk) return;
  const Effect& e = kEffects[nextEffect];
  if (e.id == 47) {  // Lethal: gentag for at nå ca. 400 ms
    for (uint8_t i = 0; i < 4; ++i) drv.setWaveform(i, e.id);
    drv.setWaveform(4, 0);
  } else {
    drv.setWaveform(0, e.id);
    drv.setWaveform(1, 0);
  }
  drv.go();
  Serial.printf("[haptik] effekt %u: %s\n", e.id, e.name);
  nextEffect = (nextEffect + 1) % (sizeof kEffects / sizeof kEffects[0]);
}

// ---- Touch (CST816D) ------------------------------------------------------
bool readTouch(int16_t& x, int16_t& y) {
  uint8_t d[7] = {0};
  Wire.beginTransmission(TP_I2C_ADDR);
  Wire.write(0x00);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(static_cast<int>(TP_I2C_ADDR), 7) != 7) return false;
  for (uint8_t& b : d) b = static_cast<uint8_t>(Wire.read());
  if (d[2] == 0) return false;
  int16_t rx = static_cast<int16_t>(((d[3] & 0x0F) << 8) | d[4]);
  int16_t ry = static_cast<int16_t>(((d[5] & 0x0F) << 8) | d[6]);
  if (TP_SWAP_XY) std::swap(rx, ry);
  if (TP_MIRROR_X) rx = LCD_WIDTH - 1 - rx;
  if (TP_MIRROR_Y) ry = LCD_HEIGHT - 1 - ry;
  x = rx;
  y = ry;
  return true;
}

// ---- Skærm ----------------------------------------------------------------
void drawTestPattern() {
  using hw::rgb565;
  const int band = LCD_HEIGHT / 4;
  hw::lcdFill(0, 0, LCD_WIDTH - 1, band - 1, rgb565(255, 0, 0));
  hw::lcdFill(0, band, LCD_WIDTH - 1, 2 * band - 1, rgb565(0, 255, 0));
  hw::lcdFill(0, 2 * band, LCD_WIDTH - 1, 3 * band - 1, rgb565(0, 0, 255));
  hw::lcdFill(0, 3 * band, LCD_WIDTH - 1, LCD_HEIGHT - 1, rgb565(255, 255, 255));
  // Orienteringsmærke: gul firkant kl. 12, sort firkant i midten.
  hw::lcdFill(170, 10, 189, 29, rgb565(255, 255, 0));
  hw::lcdFill(174, 174, 185, 185, rgb565(0, 0, 0));
}

void drawDot(int16_t x, int16_t y) {
  const int x0 = constrain(x - 5, 0, LCD_WIDTH - 10) & ~1;
  const int y0 = constrain(y - 5, 0, LCD_HEIGHT - 10) & ~1;
  hw::lcdFill(x0, y0, x0 + 9, y0 + 9, hw::rgb565(255, 0, 255));
}

// ---- Baggrundslys ---------------------------------------------------------
int backlightPct = 100;
void setBacklight(int pct) {
  backlightPct = constrain(pct, 0, 100);
  ledcWrite(PIN_BL, static_cast<uint32_t>(backlightPct * 255 / 100));
  Serial.printf("[lys] baggrundslys %d %%\n", backlightPct);
}

uint32_t pressStart = 0;
bool pressed = false;
bool longFired = false;
int32_t lastEnc = 0;
int32_t encAtLastStep = 0;
uint32_t lastStatus = 0;
uint32_t statusCount = 0;

}  // namespace

void setup() {
  Serial.begin(115200);
  const uint32_t t0 = millis();
  while (!Serial && millis() - t0 < 3000) delay(10);

  esp_chip_info_t chip;
  esp_chip_info(&chip);
  Serial.println("\n=== MTG knob bring-up ===");
  Serial.printf("[chip] model %d, rev %d, kerner %d\n", chip.model, chip.revision, chip.cores);
  Serial.printf("[chip] flash %u MB, PSRAM %u KB\n", ESP.getFlashChipSize() / (1024 * 1024),
                ESP.getPsramSize() / 1024);

  ledcAttach(PIN_BL, 50000, 8);
  setBacklight(0);

  const bool lcdOk = hw::lcdBegin();
  Serial.printf("[skærm] init %s\n", lcdOk ? "OK" : "FEJL");
  if (lcdOk) drawTestPattern();
  for (int p = 0; p <= 100; p += 10) {
    setBacklight(p);
    delay(80);
  }

  pinMode(PIN_TP_RST, OUTPUT);
  digitalWrite(PIN_TP_RST, LOW);
  delay(10);
  digitalWrite(PIN_TP_RST, HIGH);
  delay(50);
  Wire.begin(PIN_TP_SDA, PIN_TP_SCL, 400000);
  Wire.beginTransmission(TP_I2C_ADDR);
  Wire.write(0x00);
  Wire.write(0x00);  // normal tilstand, som i demoen
  Serial.printf("[touch] CST816D på 0x%02X: %s\n", TP_I2C_ADDR,
                Wire.endTransmission() == 0 ? "svarer" : "SVARER IKKE");
  pinMode(PIN_TP_INT, INPUT_PULLUP);
  attachInterrupt(PIN_TP_INT, onTouchInt, FALLING);

  hapticOk = drv.begin(&Wire);
  Serial.printf("[haptik] DRV2605L: %s\n", hapticOk ? "fundet" : "IKKE FUNDET");
  applyHapticMode();

  pinMode(PIN_ENC_A, INPUT);
  pinMode(PIN_ENC_B, INPUT);
  for (EncChannel& c : encCh) c.prev = static_cast<uint8_t>(digitalRead(c.pin));
  const esp_timer_create_args_t encArgs = {.callback = pollEncoder, .arg = nullptr,
                                           .dispatch_method = ESP_TIMER_TASK,
                                           .name = "enc", .skip_unhandled_events = true};
  esp_timer_create(&encArgs, &encTimer);
  esp_timer_start_periodic(encTimer, ENC_POLL_US);

  analogReadResolution(12);
  Serial.println("Klar. Drej, tryk og hold for at teste.");
}

void loop() {
  const uint32_t now = millis();

  // Encoder: én tælling = ét hak. Skriv tællingen og justér lyset 5 % pr. hak.
  const int32_t enc = encCount;
  if (enc != lastEnc) {
    Serial.printf("[encoder] rå tælling %ld (ændring %+ld)\n", static_cast<long>(enc),
                  static_cast<long>(enc - lastEnc));
    lastEnc = enc;
  }
  const int32_t steps = enc - encAtLastStep;
  if (steps != 0) {
    encAtLastStep = enc;
    setBacklight(backlightPct + 5 * steps);
  }

  // Touch: tryk, slip og langt tryk.
  int16_t x = 0, y = 0;
  const bool down = readTouch(x, y);
  if (down && !pressed) {
    pressed = true;
    longFired = false;
    pressStart = now;
    Serial.printf("[touch] ned ved x=%d y=%d\n", x, y);
    drawDot(x, y);
  } else if (down && pressed && !longFired && now - pressStart >= 1000) {
    longFired = true;
    lraMode = !lraMode;
    applyHapticMode();
    drawTestPattern();
  } else if (!down && pressed) {
    pressed = false;
    if (!longFired) playNextEffect();
  }

  if (now - lastStatus >= 2000) {
    lastStatus = now;
    const uint32_t mv = analogReadMilliVolts(PIN_BAT_ADC);
    Serial.printf("[status] BATT_ADC %lu mV -> skinne %.2f V | TP_INT-flanker %lu | lys %d %%\n",
                  static_cast<unsigned long>(mv), mv * BAT_DIVIDER / 1000.0f,
                  static_cast<unsigned long>(tpIntEdges), backlightPct);
    if (++statusCount % 5 == 0) {  // chip-linjen gentages, så den kan ses uden RESET
      Serial.printf("[chip] flash %u MB, PSRAM %u KB, haptik %s\n",
                    ESP.getFlashChipSize() / (1024 * 1024), ESP.getPsramSize() / 1024,
                    lraMode ? "LRA" : "ERM");
    }
  }
  delay(15);
}
