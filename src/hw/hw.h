// Tynde hardware-adaptere (opgave 11). Ingen beslutningslogik her: den ligger i lib/core.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "haptic_map.h"
#include "persist.h"

namespace hw {

// Skærm + LVGL 9: to draw buffers i PSRAM (360 x 40 px), flush via lcdBlit.
bool displayBegin();
void displayOff();
void displayOn();

// Touch (CST816D). true = trykket; koordinater i skærmens system (TP_SWAP/MIRROR fra pins.h).
bool touchBegin();
bool touchRead(int16_t& x, int16_t& y);

// Encoder: puls pr. retning (A = +1 med uret, B = -1 mod uret), aflæst hvert ENC_POLL_US.
void encoderBegin();
int16_t encoderTakeDetents();  // hak siden sidste kald

// Haptik (DRV2605L, deler I2C med touch: kald touchBegin først).
bool hapticsBegin();
void hapticsPlay(mtg::HapticEvent e, bool enabled);
bool hapticsBusy();
void hapticsPlayAlarm();  // tre vibrationer i én sekvens; afbryder det, der spiller

// Baggrundslys (LEDC på PIN_BL).
void backlightBegin();
void backlightSet(uint8_t percent);

// Strøm. BATT_ADC måler 5V-skinnen (se pins.h). Over ca. 4,5 V tolkes som USB.
bool batteryAvailable();
int8_t batteryPercent();  // -1 = ukendt (fx på USB, hvor batteriet ikke kan måles)
bool usbPowered();
bool charging();

// NVS via Preferences. Generisk blob-lager.
size_t blobLoad(const char* ns, const char* key, uint8_t* buf, size_t cap);  // 0 = intet
bool blobSave(const char* ns, const char* key, const uint8_t* buf, size_t len);

// MTG's gemte spil: navnerum "mtg", nøgle "state".
bool storeLoad(mtg::SavedData& out);
bool storeSave(const mtg::SavedData& d);

// Dvale.
void lightSleepEnter();  // skærm slukket, CPU 80 MHz
void lightSleepExit();   // skærm tændt, CPU 240 MHz
[[noreturn]] void deepSleepEnter();  // ext1-vækning på touch-INT og encoder

}  // namespace hw
