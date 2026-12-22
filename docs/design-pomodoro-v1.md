# Flere apps og pomodoro v1 – designspec

Status: besluttet (grill-session 2026-12-22). Grundlag for implementeringsplanen.
Bygger videre på `docs/design-v1.md` (MTG v1), som stadig gælder for MTG-appen. Specen er på dansk, og enhedens UI er på engelsk.

## 1. Mål

- Én firmware med flere apps. Den første nye app er en pomodoro-timer.
- Det skal være billigt at tilføje flere apps senere: en ny app er ét modul, ét ikon og én linje i app-listen.
- MTG-appens adfærd ændres ikke, bortset fra `Home` i menuen (§3).

## 2. Startskærm (launcher)

- **Enheden starter altid på startskærmen** med den sidst brugte app valgt. Ét tryk åbner den.
- **Karrusel:** én app ad gangen. Et stort ikon (ca. 96 px) står i midten med navnet under. Nabo-apps kan anes i kanterne, og prikker nederst viser placeringen.
- **Drej** skifter app, ét hak pr. app. Ved første og sidste app er der stop med et blødt bump (ingen wrap).
- **Tryk et vilkårligt sted** åbner den valgte app.
- Ikonerne genereres af et script (A8-masker som poison-dråben). MTG får et neutralt ikon (et hjerte med et tal), ikke Magic-logoet, som er varemærkebeskyttet. Pomodoro får et stopur.
- Den sidst brugte app gemmes i flash, når en app åbnes.

## 3. Fælles for alle apps

- **`Home`** står i hver apps menu lige før `Close` og fører til startskærmen. I MTG er menuen herefter: `Undo`, `New game`, `New setup`, `Brightness`, `Haptics`, `Home`, `Close`.
- **Hver app gemmer sin egen tilstand** i sit eget NVS-navnerum. MTG beholder sit nuværende format, så gemte spil overlever opdateringen.
- **Lysstyrke og haptik er fælles** for alle apps og gemmes i et system-navnerum. Ved første opstart efter opdateringen overtages MTG's gemte lysstyrke og haptik.
- **Når man forlader en app** (via `Home`), lægges ventende ændringer sammen og gemmes. Pomodoro sættes på pause.
- Reglerne for input, der vækker skærmen (det første input vækker kun), gælder i alle apps og på startskærmen.
- Hver app bestemmer selv sine regler for dæmpning og dvale (§6 for pomodoro). Startskærmen og MTG bruger reglerne fra `design-v1.md` §9.

## 4. Pomodoro: forløb

- **Klassisk forløb:** arbejde 25 min, kort pause 5 min, og en lang pause på 15 min efter hver 4. arbejdsperiode. Derefter forfra.
- **Indstillinger** i pomodoro-menuen: `Focus` (1–90 min), `Break` (1–90 min), `Long break` (1–90 min) og `Rounds` (2–6). De gemmes i flash.
- **Halvautomatisk:** når en periode slutter, kommer alarmen (§7). Næste periode starter først ved tryk.
- **Tæller:** antal afsluttede arbejdsperioder vises i forløbet og gemmes. Uden ur kan den ikke nulstilles ved midnat, så den nulstilles med `Reset count`.

## 5. Pomodoro: betjening og skærm

**Betjening:**

| Handling | Venter eller stoppet | Kører | Pause |
|---|---|---|---|
| Tryk et vilkårligt sted | Starter perioden | Pause | Fortsætter |
| Drej | Ændrer den næste periodes længde med 1 min pr. hak, kun denne gang (kun i "venter"; i en stoppet alarm gør drej ingenting) | Ingenting, heller ingen vibration | Ingenting |
| Hold fingeren på tallet i 1 s | Menuen | Menuen (timeren kører videre) | Menuen |

- Der er ingen særlig midterzone. Tallet fylder midten, og hold på tallet (inden for ca. 110 px fra centrum) åbner menuen med den samme ring og de samme tik som i MTG.
- Langt tryk uden for tallet stopper en alarm, der ringer, og gør ellers ingenting.
- **Menu:** `Skip`, `Stop`, `Focus 25`, `Break 5`, `Long break 15`, `Rounds 4`, `Alarm on`, `Reset count`, `Brightness`, `Haptics`, `Home`, `Close`. Værdipunkter ændres ved at trykke og derefter dreje, som `Brightness` i MTG.
  - `Skip`: afslutter perioden og går til "venter" på den næste. En sprunget arbejdsperiode tæller ikke.
  - `Stop`: tilbage til "venter" på den samme periode med fuld længde.
- Menuen lukker af sig selv efter 10 s uden input, som i MTG.

**Skærm:**

- **Nedtælling** i midten som `24:59` i Barlow Condensed (ca. 110 px). Under 1 minut vises `0:42`.
- **Ring langs kanten** viser resten af perioden. Den er fuld ved start og løber ned mod uret.
- **Periodens type** vises med farve og ord under tallet: arbejde = orange `#E69F00` og `Focus`, kort pause = blå `#56B4E9` og `Break`, lang pause = grøn `#009E73` og `Long break`.
- **Forløbet** vises som `Rounds` prikker over tallet. Afsluttede arbejdsperioder i den aktuelle runde er fyldte.
- **Tilstande:**
  - Venter: tallet viser den næste periodes længde, og `Tap to start` står under. Ringen er fuld, men dæmpet.
  - Kører: som ovenfor.
  - Pause: tallet er gråt, og der står `Paused`. Intet blink.
  - Alarm: se §7.
- Skærmen vender mod brugeren med kablet nedad. Ingen rotation.

## 6. Pomodoro: dæmpning, dvale og strømsvigt

- **Kører:** skærmen dæmpes efter 1 min uden input (30 %, eller den valgte lysstyrke, hvis den er lavere). Tal og ring kan stadig aflæses.
- **På USB** slukker skærmen aldrig, mens timeren kører eller står på pause. Sættes USB i, mens skærmen er slukket, tænder den igen (dæmpet).
- **På batteri** slukker skærmen efter 15 min uden input. Timeren tæller videre, og alarmen tænder skærmen.
- **Ingen dyb dvale**, mens timeren kører, står på pause eller har en alarm, der ringer. Dyb dvale er kun tilladt i "venter" (og efter alarmen, se næste punkt) efter 60 min uden input, som i MTG.
- **Når alarmen er holdt op med at ringe** (stoppet, eller efter 5 min), gælder det samme som i "venter": skærmen slukker efter 15 min på batteri, og dyb dvale følger efter 60 min.
- **Venter og pause:** dæmpning efter 3 min, som i MTG.
- **Det første input vækker kun.** Et tryk på en dæmpet skærm sætter ikke timeren på pause.
- **Strømsvigt:** resttiden gemmes hvert minut og ved hver pause. Efter genstart står perioden på pause med den sidst gemte resttid. Højst 1 minut går tabt. Timeren løber aldrig videre efter en genstart.

## 7. Pomodoro: alarm

- **Mønster:** tre kraftige vibrationer (ca. 0,2 s hver med ca. 0,2 s pause). Gentages hvert 30. sekund i op til 5 minutter, derefter stopper vibrationerne.
- **Skærmen vågner** til den valgte lysstyrke, også fra dæmpet eller slukket. Ringen er fuld i den næste periodes farve, og der står `Focus time`, `Break time` eller `Long break time` med `Tap to start` under.
- **Skærmen forbliver tændt**, så længe alarmen ringer.
- **Overtid** tæller op under teksten i gråt, fx `+2:15`, indtil den næste periode startes.
- **Det første tryk eller drej stopper kun alarmen.** Hele trykket bruges til det: at slippe eller holde videre starter ikke en periode og åbner ikke menuen. Et nyt tryk starter den næste periode.
- **`Alarm on/off`** i pomodoro-menuen styrer alarmens vibrationer. Den fælles `Haptics`-indstilling påvirker ikke alarmen. Skærmen vågner, selv om alarmen er slået fra.

## 8. Ikke med i v1

- Lyd. Waveshares lydchip og mikrofon er ikke koblet til, og det er uvist, om de sidder på S3'en.
- At pomodoro kører videre i baggrunden, mens en anden app er åben.
- Statistik over dage (der er intet ur).
- Ændring af tiden, mens en periode kører.
