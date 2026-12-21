# MTG-livstæller v1 – designspec

Status: besluttet (grill-session 2026-12-21). Grundlag for implementeringsplanen.
Specen er skrevet på dansk. Enhedens UI er på engelsk, og UI-tekster står i `code`-format nedenfor.

## 1. Hardware og stack

| Del | Valg |
|---|---|
| Board | Waveshare ESP32-S3-Knob-Touch-LCD-1.8 |
| Skærm | ST77916, QSPI, 360×360, rund (ca. 46 mm i diameter) |
| Touch | CST816D |
| Input | Roterende encoder uden trykknap. Én puls pr. hak, ikke kvadratur (se §12) |
| Haptik | DRV2605L |
| Hukommelse | 16 MB flash, 8 MB PSRAM |
| Strøm | LiPo-batteri som primær kilde, og den kan også køre på USB (se §8) |
| Stack | PlatformIO + Arduino + LVGL |
| Mål | Kun ESP32-S3. Den ekstra ESP32-coprocessor røres ikke. |

**Backup af fabriksfirmwaren** blev fravalgt 2026-12-21: fabriksfirmwaren skal ikke bruges igen. Hvis hardwaren skal fejlsøges, er Waveshares demofirmware fallback. ESP32-S3's download-tilstand ligger i ROM, så boardet kan altid flashes igen (BOOT + RESET).

Projektet bruger sin egen `partitions.csv` til 16 MB med en NVS-partition på 24 KB.

**USB-C:** Stikkets retning vælger, hvilken chip computeren forbindes til. Den ene vej giver ESP32-S3'en (`/dev/cu.usbmodem…`, indbygget USB). Den anden vej giver ESP32-coprocessoren (`/dev/cu.usbserial…`), som ikke må flashes.

## 2. Afgrænsning af v1

- Offline, ingen netværk (ingen Wi-Fi/BLE, intet ur).
- Én enhed midt på bordet styrer hele bordet, 2–4 spillere.
- Tællere: liv, poison og commander damage (commander damage kun i Commander-format).
- UI-sprog: engelsk.
- **Ikke i v1:** energy, experience, monarch/initiative, spillernavne, valgfrie farver, mere end 4 spillere, rotation af layoutet, netværk, flere sprog, lyssensor, timeouts der kan indstilles, egne haptiske bølgeformer.

## 3. Skærmlayout

- **Bordvisning:** skærmen er delt i lige store sektorer, 180° / 120° / 90° ved 2 / 3 / 4 spillere. Hver sektor er roteret, så den vender mod sin spiller.
- Hver plads har en fast farve (§10), som også bruges til at vise commander damage.
- **Sektorindhold:**
  - Livet står stort.
  - Poison vises som ikon og tal, men kun når værdien er over 0.
  - Commander damage vises som en markering, når en spiller har taget mindst 15 fra den samme commander.
- **Midterzone:** en neutral cirkel med en radius på ca. 60–70 px, som ikke hører til nogen sektor. Den viser formatikonet, en batteribue når niveauet er under 20 % (§8), et lyn under opladning, og `Undo` i 10 sekunder efter et nyt spil (§6).
- Bordets fysiske tilpasning sker ved at dreje enheden. Der er ingen softwarerotation.

## 4. Interaktion

### 4.1 Liv (bordvisning)
- **Tryk på en sektor** vælger spilleren. Den valgte sektor fremhæves, og de andre dæmpes.
- Valget har **ingen timeout** og varer indtil næste tryk på en sektor.
- **Drej:** ét hak er ±1 liv, uden acceleration. Hvert hak giver et haptisk tik (§9).
- Ændringen vises først som en ventende ændring (fx `−3`) ved siden af livet. Efter **2 sekunder** uden drej lægges den sammen med livet.
- Et kort tryk på midten i bordvisningen gør ingenting.

### 4.2 Detaljevisning (poison og commander damage)
- **Langt tryk på en sektor** åbner spillerens detaljevisning. Hele skærmen roteres, så den vender mod spilleren.
- Langs kanten står tællerne: poison og, i Commander-format, én commander-damage-plads pr. modstander i modstanderens farve.
- Tryk på en tæller for at vælge den, og drej for at ændre den, med samme mekanik som liv.
- **Commander damage trækker automatisk tilsvarende fra livet** (med haptisk bekræftelse).
- Poison og commander damage kan ikke gå under 0.
- Et tryk i midten, eller **5 sekunder** uden aktivitet, sender én tilbage til bordvisningen.

### 4.3 Dødelige grænser
- 10 poison eller 21 commander damage fra den samme commander giver sektoren en mørkerød baggrund (§10). Den blinker ikke, men der kommer en tydelig haptisk vibration.
- Spilleren fjernes ikke automatisk.

## 5. Opsætning af spil

Man drejer for at vælge og trykker for at bekræfte:

0. **`Same as last`** er valgt fra starten, så det kræver ét tryk.
1. **Format:** `Standard` (20 liv, uden commander damage), `Commander` (40 liv, med commander damage) eller `Custom` (startliv 1–99, uden commander damage).
2. **Antal spillere:** 2, 3 eller 4.
3. **Start:** spillet begynder med det samme.

## 6. Menu, fortryd og nyt spil

- **Hold midten i 1 sekund** for at åbne menuen (ændret fra 2 s efter test på boardet). En ring fyldes, mens man holder, og der kommer et haptisk tik hvert 0,25 sekund. Slipper man før tid, sker der ingenting.
- **Menupunkter** (drej og tryk):
  - `Undo` (standardvalg)
  - `New game` (samme opsætning)
  - `New setup`
  - `Brightness` (5 trin. Skærmen ændrer sig, mens man drejer. Standard er 60 %)
  - `Haptics` (on/off)
  - `Close`
- Menuen viser batteriniveauet i procent i en lille linje (§8).
- **Fortryd-historik:** de seneste 30 ændringer, der er lagt sammen (liv, poison og commander damage). Den gemmes kun i RAM.
- **Nyt spil kan fortrydes:** I 10 sekunder efter `New game` står der `Undo` i midten, og et tryk henter det gamle spil tilbage. Der er ingen "Er du sikker?"-dialoger.

## 7. Gemning i flash

- **Lager:** NVS via Arduino `Preferences`.
- **Indhold:** én struct med:
  - skemaversion og CRC
  - sidst brugte opsætning
  - indstillinger (lysstyrke og haptik til/fra)
  - det aktuelle spil (liv, poison og commander damage pr. spiller)

  Hvis versionen er ukendt eller CRC'en er forkert, kasseres dataene, og man kommer til opsætningen med standardindstillinger.
- **Gemmes ikke:** fortryd-historikken.
- **Hvornår:** når en ændring er lagt sammen med livet, højst én gang hvert 5. sekund, og altid med det samme ved `New game`, `New setup`, ændrede indstillinger, batteri på 5 % og deep sleep. Der skrives aldrig ved hvert hak på knappen.
- **Opstart:** Hvis der er et gyldigt gemt spil, vises en startskærm med **`Continue`** (standardvalg) og **`New game`**. Ellers går den direkte til opsætningen. Da der ikke er noget ur, kendes spillets alder ikke, og derfor er der ingen automatisk fortsættelse.

## 8. Strøm og batteri

- Den normale brug er på batteri: en LiPo på ca. 1000–2000 mAh, der sidder i eller under knappen. Den fungerer også på USB, og man kan spille, mens den lader.
- **Batteriindikator:**
  - Over 20 % vises der intet under spillet.
  - Under 20 % vises en tynd bue i midterzonen.
  - Menuen viser altid procent.
  - Under opladning vises et lyn i midterzonen.
- **Lavt batteri:**
  - **15 %:** én haptisk advarsel, og buen bliver rød.
  - **5 %:** spillet gemmes med det samme (uden om grænsen på 5 sekunder), og der vises `Charge`.
- **Hvis batterispændingen ikke kan måles** (ingen spændingsdeler på en ADC-pin): indikatoren og advarslerne droppes i v1. Gem-reglerne i §7 begrænser tabet, hvis strømmen forsvinder, til højst 5 sekunder.

## 9. Lysstyrke, dæmpning og dvale

| Tilstand | Hvornår | Hvad sker der |
|---|---|---|
| Aktiv | Ved input | Den valgte lysstyrke |
| Dæmpet | Efter 3 min uden input | 30 % lysstyrke, eller den valgte, hvis den er lavere. Livet kan stadig læses, og intet skjules. |
| Dvale | Efter 15 min uden input, **kun på batteri** | Baggrundslyset slukkes, LVGL pauses, og CPU'en går ned i frekvens. RAM bevares, også fortryd-historikken. |
| Dyb dvale | Efter 60 min i dvale, **kun på batteri** | Spillet gemmes, og der gås i deep sleep. Når den vækkes, starter den på startskærmen med `Continue`. |

- På USB dæmpes skærmen, men den går aldrig i dvale.
- **Det første input vækker kun.** Når skærmen er dæmpet eller i dvale, vækker det første tryk eller drej skærmen og bliver derefter ignoreret. Det ændrer aldrig en værdi.
- En ventende ændring lægges sammen og gemmes, før der dæmpes.
- Opvågning fra deep sleep sker via touch-interruptet eller encoderens pin (`ext1`-wakeup), hvis de ligger på RTC-GPIO'er (§12). Ellers dropper man dyb dvale og nøjes med almindelig dvale.
- Laveste lysstyrke er 20 %. Ved 15 % var skærmen for mørk at læse (§12), så `Brightness` har trinene 20/40/60/80/100 %.
- Timeouts (3/15/60 min) er konstanter i koden og kan ikke ændres i menuen.

## 10. Farver, font og sprog

**Font:**
- **Tal:** en kondenseret, fed font (*Barlow Condensed Bold* eller *Roboto Condensed Bold*, OFL/Apache). Den genereres med `lv_font_conv` med kun `0–9 + −`, 4 bpp, i én størrelse pr. layout:
  - 2 spillere: ca. 110 px
  - 3 spillere: ca. 90 px
  - 4 spillere: ca. 72 px (tegnhøjde ca. 9 mm, kan læses på en meters afstand)
- **Menu og etiketter:** ca. 20–24 px. Da UI'et er engelsk, er ASCII (`0x20–0x7E`) nok, og LVGL's indbyggede Montserrat kan bruges.
- Fonte skaleres aldrig. Der genereres en font i den rigtige størrelse.

**Sprog:** Hele UI'et er på engelsk (`Continue`, `New game`, `Undo`, `New setup`, `Same as last`, `Brightness`, `Haptics`, `Charge`, `Close`, `poison`, `commander`). Alle tekster samles i `strings.h`.

**Farver:**
- Sort baggrund og hvide tal.
- Pladsernes farver kommer fra Okabe-Ito-paletten, som kan skelnes med farveblindhed:

  | Plads | Farve | Hex |
  |---|---|---|
  | 1 | Orange | `#E69F00` |
  | 2 | Himmelblå | `#56B4E9` |
  | 3 | Blågrøn | `#009E73` |
  | 4 | Rødlig lilla | `#CC79A7` |

- **Rød er reserveret til den dødelige tilstand og batteri på 15 %**. Ingen plads er rød.
- Sektorens baggrund er en mørk tone af pladsfarven (ca. 20 %), og tallet er hvidt.
- Den valgte sektor får en kant i fuld farve langs yderkanten.
- Sektorer, der ikke er valgt, dæmpes en smule, men tallene forbliver hvide og kan læses.
- En ventende ændring (`−3`) står i pladsfarven og ikke i hvid.
- Den dødelige tilstand har en mørkerød baggrund (ca. `#8B0000`) med hvide tal og blinker ikke.
- Tallene er aldrig farvede. Det giver for dårlig kontrast med blå og lilla.

## 11. Haptik (DRV2605L)

Princip: få signaler, som er tydeligt forskellige, og stilhed som standard. Effektnumrene er fra ROM-biblioteket og samles som navngivne konstanter i `haptics.h`.

| Hændelse | Konstant | ROM-effekt |
|---|---|---|
| Hak på encoderen | `HAPTIC_TICK` | 24 Sharp Tick |
| Vælg sektor | `HAPTIC_SELECT` | 4 Sharp Click |
| Ændring lagt sammen | – | Ingen |
| Commander damage trækker også fra livet | `HAPTIC_DOUBLE` | 10 Double Click |
| Tæller rammer bunden (0) | `HAPTIC_BUMP` | 7 Soft Bump |
| Hold midten: ring fyldes (hvert 0,25 sek.) | `HAPTIC_TICK` | 24 Sharp Tick |
| Menuen åbner | `HAPTIC_CONFIRM` | 1 Strong Click |
| Fortryd | `HAPTIC_BUMP` | 7 Soft Bump |
| Dødelig grænse | `HAPTIC_LETHAL` | 47 Buzz, ca. 400 ms |
| Batteri på 15 % | `HAPTIC_WARN` | 12 Triple Click |
| Opvågning | – | Ingen |

- **Hak begrænses i hastighed.** Hvis en effekt stadig kører, springes et nyt hak over og sættes ikke i kø.
- `Haptics` off i menuen slår alle effekter fra.
- ROM-biblioteket vælges efter motortypen: bibliotek 6 til LRA og 1–5 til ERM (§12).

## 12. Tjekliste for hardwaren (verificeret på det fysiske board 2026-12-21)

Kilder: Waveshares diagram og Arduino-demo samt målinger med bring-up-firmwaren (`pio run -e bringup`). Alle pins står med kilde i `src/board/pins.h`.

- [x] **Backup af fabriksfirmwaren:** fravalgt (se §1).
- [x] **Chip:** ESP32-S3 med 16 MB flash og 8 MB PSRAM (octal, `qio_opi`). Målt.
- [x] **Skærm:** ST77916 over QSPI virker med Waveshares init-sekvens og egen driver (`src/hw/lcd_qspi.*`). Billedet vender rigtigt, når USB-kablet peger mod en selv.
- [x] **Touch:** CST816D på I2C 0x15. Koordinaterne passer præcist uden byt eller spejling. Interruptet (GPIO 9) virker.
- [x] **Trykknap på encoderen:** nej. Diagrammet har kun A og B (GPIO 8 og 7).
- [x] **Encoder-type:** ikke kvadratur. Et hak med uret giver én lav puls på A (+1), mod uret én på B (−1). Linjerne aflæses hvert 3. ms med debounce, som i Waveshares `bidi_switch_knob`. Målt: et hak = præcis 1 i begge retninger, og 5 hurtige hak = 5.
- [x] **Haptikmotor:** diagrammet kalder forbindelserne LRA, mens demoen bruger ERM. Alle 7 effekter kan mærkes tydeligt i LRA-tilstand (bibliotek 6), som derfor bruges. Effekterne finjusteres i opgave 13.
- [x] **Baggrundslys:** PWM på GPIO 47 (LEDC, 50 kHz, 8 bit), aktiv høj. Ved 15 % er skærmen for mørk at læse, så den laveste lysstyrke er 20 % (§9).
- [x] **RTC-GPIO'er til deep sleep:** touch-interruptet (GPIO 9) og encoderen (GPIO 8 og 7) ligger alle i GPIO 0–21 og kan derfor vække via `ext1`. Selve vækningen er ikke prøvet endnu (opgave 12).
- [x] **Batteristik og ladekreds:** ja, ifølge Waveshare: MX1.25-stik til en 3,7 V LiPo og en ladekreds på boardet.
- [ ] **Batterispænding:** `BATT_ADC` (GPIO 1) måler 5V-skinnen gennem en 10k/10k-deler, ikke batteriet direkte. På USB måles 4,71–4,93 V. Det er ikke målt, hvad den viser på batteri alene. Hvis den ikke følger batteriets spænding, droppes batteriindikatoren i v1 (§8). Kræver et batteri i stikket.
- [x] **USB-detektering:** nej. Der er ingen VBUS-detektering på S3-siden. Hvis batterimålingen virker, kan en spænding over ca. 4,5 V på `BATT_ADC` tolkes som USB. Ellers antages batteri, og "aldrig dvale på USB" (§9) bortfalder.
