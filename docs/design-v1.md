# MTG-livstæller v1 – designspec

Status: besluttet (grill-session 2026-12-21). Grundlag for implementeringsplanen.

## 1. Hardware og stack

| Del | Valg |
|---|---|
| Board | Waveshare ESP32-S3-Knob-Touch-LCD-1.8 |
| Skærm | ST77916, QSPI, 360×360, rund |
| Touch | CST816D |
| Input | Roterende encoder (antages uden trykknap – verificeres på hardware) |
| Haptik | DRV2605L |
| Hukommelse | 16 MB flash, 8 MB PSRAM |
| Stack | PlatformIO + Arduino + LVGL |
| Mål | Kun ESP32-S3. Den ekstra ESP32-coprocessor røres ikke. |

**Første skridt, før der flashes noget:** backup af fabriksfirmwaren.

```bash
esptool.py --chip esp32s3 read_flash 0 0x1000000 factory_backup.bin
```

Gem også fabrikkens partitionstabel (offset `0x8000`, dekodes med `gen_esp32part.py`). Projektet bruger sin egen `partitions.csv` til 16 MB med en NVS-partition på mindst 24 KB.

## 2. Afgrænsning af v1

- Offline, ingen netværk (ingen Wi-Fi/BLE, intet ur).
- Én enhed midt på bordet styrer hele bordet, 2–4 spillere.
- Tællere: liv, poison og commander damage (commander damage kun i Commander-format).
- **Ikke i v1:** energy, experience, monarch/initiative, spillernavne, valgfrie farver, mere end 4 spillere, rotation af layoutet, netværk.

## 3. Skærmlayout

- **Bordvisning:** skærmen er delt i lige store sektorer, 180° / 120° / 90° ved 2 / 3 / 4 spillere. Hver sektor er roteret, så den vender mod sin spiller.
- Hver plads har en fast farve (plads 1 rød, plads 2 blå osv.), som også bruges til at vise commander damage.
- **Sektorindhold:**
  - Livet står stort.
  - Poison vises som ikon og tal, men kun når værdien er over 0.
  - Commander damage vises som en markering, når en spiller har taget mindst 15 fra den samme commander.
- **Midterzone:** en neutral cirkel med en radius på ca. 60–70 px, som ikke hører til nogen sektor. Den viser formatikonet.
- Bordets fysiske tilpasning sker ved at dreje enheden. Der er ingen softwarerotation.

## 4. Interaktion

### 4.1 Liv (bordvisning)
- **Tryk på en sektor** vælger spilleren. Den valgte sektor fremhæves, og de andre dæmpes.
- Valget har **ingen timeout** og varer indtil næste tryk på en sektor.
- **Drej:** ét hak er ±1 liv, uden acceleration. Hvert hak giver et haptisk klik.
- Ændringen vises først som en ventende ændring (fx "−3") ved siden af livet. Efter **2 sekunder** uden drej lægges den sammen med livet.
- Et kort tryk på midten i bordvisningen gør ingenting.

### 4.2 Detaljevisning (poison og commander damage)
- **Langt tryk på en sektor** åbner spillerens detaljevisning. Hele skærmen roteres, så den vender mod spilleren.
- Langs kanten står tællerne: poison og, i Commander-format, én commander-damage-plads pr. modstander i modstanderens farve.
- Tryk på en tæller for at vælge den, og drej for at ændre den, med samme mekanik som liv.
- **Commander damage trækker automatisk tilsvarende fra livet** (med haptisk bekræftelse).
- Et tryk i midten, eller **5 sekunder** uden aktivitet, sender én tilbage til bordvisningen.

### 4.3 Dødelige grænser
- 10 poison eller 21 commander damage fra den samme commander får sektoren til at blive rød, og der kommer en tydelig haptisk vibration.
- Spilleren fjernes ikke automatisk.

## 5. Opsætning af spil

Man drejer for at vælge og trykker for at bekræfte:

0. **"Samme som sidst"** er valgt fra starten, så det kræver ét tryk.
1. **Format:** Standard (20 liv, uden commander damage), Commander (40 liv, med commander damage) eller Custom (startliv 1–99, uden commander damage).
2. **Antal spillere:** 2, 3 eller 4.
3. **Start:** spillet begynder med det samme.

## 6. Menu, fortryd og nyt spil

- **Hold midten i 2 sekunder** for at åbne menuen. En ring fyldes, mens man holder, og der kommer et svagt haptisk tik. Slipper man før tid, sker der ingenting.
- **Menupunkter** (drej og tryk): **Fortryd** (standardvalg), **Nyt spil** (samme opsætning), **Ny opsætning**, **Luk**.
- **Fortryd-historik:** de seneste 30 ændringer, der er lagt sammen (liv, poison og commander damage). Den gemmes kun i RAM.
- **Nyt spil kan fortrydes:** I 10 sekunder efter Nyt spil står der "Fortryd" i midten, og et tryk henter det gamle spil tilbage. Der er ingen "Er du sikker?"-dialoger.

## 7. Gemning i flash

- **Lager:** NVS via Arduino `Preferences`.
- **Indhold:** én struct med skemaversion, CRC, sidst brugte opsætning og det aktuelle spil (liv, poison og commander damage pr. spiller). Hvis versionen er ukendt eller CRC'en er forkert, kasseres dataene, og man kommer til opsætningen.
- **Gemmes ikke:** fortryd-historikken.
- **Hvornår:** når en ændring er lagt sammen med livet, højst én gang hvert 5. sekund, og altid med det samme ved Nyt spil og Ny opsætning. Der skrives aldrig ved hvert hak på knappen.
- **Opstart:** Hvis der er et gyldigt gemt spil, vises en startskærm med **Fortsæt** (standardvalg) og **Nyt spil**. Ellers går den direkte til opsætningen. Da der ikke er noget ur, kendes spillets alder ikke, og derfor er der ingen automatisk fortsættelse.

## 8. Åbne punkter (ikke besluttet endnu)

- Kan encoderen trykkes ned? Det skal verificeres på hardwaren. Designet afhænger ikke af det.
- Lysstyrke, dæmpning og dvale.
- Batteri og opladning, og om der skal vises batteriniveau.
- Præcise haptiske effekter (DRV2605L-bibliotekets effekt-ID'er pr. hændelse).
- Konkrete farver og font til sektorerne.
