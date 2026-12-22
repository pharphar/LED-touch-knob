# Accepttest: startskærm og pomodoro v1

Udføres på boardet med firmwaren fra `pio run -e knob` (`mtg-knob.bin`). Hver linje er en handling og det forventede resultat. Afkryds, når den er bestået. Skriv afvigelser i en note under linjen.

Tip: sæt `Focus` til 1 min og `Break` til 1 min i pomodoro-menuen under testen, så du ikke skal vente 25 minutter. Sæt dem tilbage bagefter.

## Opdatering fra MTG v1 (§3, Review Focus 1)

- [ ] Flash den nye firmware oven på MTG v1 med et spil i gang → startskærmen vises med `Life` (hjertet) valgt.
- [ ] Tryk → MTG viser `Continue`. Tryk → samme spil og samme liv som før opdateringen.
- [ ] Lysstyrken er den samme som før opdateringen (MTG's indstilling er overtaget).

## Startskærm (§2)

- [ ] Ikonet står i midten med navnet under. Nabo-appen kan anes i kanten, og prikker nederst viser placeringen.
- [ ] Drej med uret → `Pomodoro` (stopuret) vælges med et tik. Drej videre → blødt bump, ingen wrap.
- [ ] Drej mod uret tilbage til `Life` → tik. Drej videre → bump.
- [ ] Tryk et vilkårligt sted → den valgte app åbner.
- [ ] Åbn `Pomodoro`, gå `Home`, træk USB ud og sæt det i igen → startskærmen med `Pomodoro` valgt.

## Fælles (§3)

- [ ] MTG: hold midten 1 s → menuen har `Undo`, `New game`, `New setup`, `Brightness`, `Haptics`, `Home`, `Close`.
- [ ] MTG: drej et liv (ventende `−2`), hold midten → `Home` → startskærmen. Åbn `Life` igen → ændringen er lagt sammen, og spillet er det samme.
- [ ] Skift lysstyrke i MTG-menuen → gå `Home` → åbn `Pomodoro` → menuen viser samme `Brightness`, og skærmen har samme lysstyrke.
- [ ] Slå `Haptics` fra i pomodoro-menuen → åbn `Life` → ingen tik ved drej. Slå det til igen.
- [ ] Pomodoro kører → `Home` → åbn `Pomodoro` igen → perioden står på `Paused` med samme resttid.

## Pomodoro: forløb og betjening (§4, §5)

- [ ] Første gang: `25:00`, `Focus` i orange, 4 tomme prikker, `Tap to start`, ringen fuld men dæmpet.
- [ ] Drej i "venter" → længden ændres 1 min pr. hak med tik. Ved 1 og 90 min → bump. Menuen viser stadig den gemte `Focus`-værdi.
- [ ] Tryk → nedtællingen starter, ringen løber ned mod uret, `Tap to start` forsvinder.
- [ ] Drej, mens den kører → ingenting, ingen vibration.
- [ ] Tryk → tallet bliver gråt med `Paused`, intet blink. Tryk igen → fortsætter fra samme tid.
- [ ] Hold fingeren på tallet 1 s → holde-ringen fyldes i 4 trin med tik, og menuen åbner. Timeren kører videre i baggrunden.
- [ ] Langt tryk ude ved kanten (uden for tallet) → ingenting.
- [ ] Menuen viser 5 punkter omkring det valgte og ruller. Drej forbi første/sidste punkt → bump.
- [ ] `Focus` → tryk → værdien får kant → drej → tryk → gemt. Under 1 minut vises tiden som `0:42`.
- [ ] `Skip` under `Focus` → næste periode er `Break` i blå, og prikken tælles ikke.
- [ ] `Stop` → tilbage til "venter" på `Focus` med fuld længde.
- [ ] Gennemfør 4 korte `Focus`-perioder → efter den 4. er næste `Long break` i grøn med alle prikker fyldte. Efter den lange pause → prikkerne tømmes.
- [ ] `Reset count (N)` viser antallet af afsluttede arbejdsperioder. Tryk → `(0)`.
- [ ] Menuen lukker af sig selv efter 10 s uden input.

## Alarm (§7, Review Focus 3)

- [ ] En periode slutter → tre kraftige vibrationer. Skærmen tænder fuldt (også fra dæmpet), ringen er fuld i næste periodes farve, og der står fx `Break time` med `Tap to start`.
- [ ] Overtid tæller op i gråt som `+0:15`, `+1:02`.
- [ ] Rør intet → vibrationerne gentages hvert 30. sekund og stopper efter 5 min. Skærmen dæmpes ikke, mens alarmen ringer.
- [ ] Ny alarm: kort tryk → alarmen stopper, men perioden starter IKKE. Nyt tryk → perioden starter.
- [ ] Ny alarm: tryk på tallet i ca. 0,3 s og slip → alarmen stopper, perioden starter IKKE.
- [ ] Ny alarm: hold fingeren på tallet i 1–2 s → alarmen stopper, menuen åbner IKKE, og der kommer ingen tik. Slip og hold igen 1 s → menuen åbner.
- [ ] Ny alarm: drej ét hak → alarmen stopper, intet andet sker. Drej igen → ingenting.
- [ ] Ny alarm: langt tryk ude ved kanten → alarmen stopper.
- [ ] Slå `Alarm off` i menuen → næste periodeslut: ingen vibration, men skærmen vågner med alarmteksten.
- [ ] Med `Haptics` slået fra og `Alarm on` → alarmen vibrerer stadig.

## Strøm (§6, Review Focus 2, 4, 5)

- [ ] Kører på USB: efter 1 min uden input dæmpes skærmen (30 %). Tal og ring kan læses. Skærmen slukker aldrig.
- [ ] Dæmpet skærm, mens den kører: tryk → skærmen vågner, timeren pauser IKKE. Næste tryk pauser.
- [ ] Pause på USB: dæmpes efter 3 min, slukker aldrig.
- [ ] Kører på batteri: efter 15 min uden input slukker skærmen. Timeren tæller videre, og alarmen tænder skærmen ved periodens slut.
- [ ] Kører på batteri med slukket skærm → sæt USB i → skærmen tænder igen (dæmpet).
- [ ] Ingen dyb dvale, mens timeren kører, står på pause eller alarmen ringer (efter 60+ min uden input vækker et drej skærmen med det samme, uden genstart).
- [ ] Efter en stoppet alarm på batteri: skærmen slukker efter 15 min og går i dyb dvale efter yderligere 60 min.
- [ ] Strømsvigt: timeren kører, træk USB ud (uden batteri) midt i en periode, vent, sæt i igen → `Pomodoro` → perioden står på `Paused` med højst 1 min mere end ved strømsvigtet.
- [ ] Strømsvigt under alarm → efter genstart står den på "venter" på næste periode.

## Noter

- Batterimåling er stadig ikke afprøvet uden USB (se `docs/design-v1.md` §12). Batteritestene ovenfor kræver et LiPo i stikket.
