# Accepttest v1

Udføres på boardet med firmwaren fra `pio run -e knob`. Hver linje er en handling og det forventede resultat. Afkryds, når den er bestået. Skriv afvigelser i en note under linjen.

Sæder: sæde 1 er nederst (orange), og derefter følger de med uret: blå, grøn og lilla. Med uret på knappen er +1.

## Opstart og opsætning (§5, §7)

- [ ] Første opstart (intet gemt) → opsætningen med `Same as last` valgt og "Commander - 4 players - 40 life" under titlen.
- [ ] Tryk → spillet starter med 4 sektorer og 40 liv.
- [ ] Hold midten 1 s → `New setup` → drej til `Change`, tryk → `Format`. Drej til `Standard`, tryk → `Players`. Drej til 2, tryk → 2 sektorer med 20 liv.
- [ ] `Custom` → `Starting life` med stort tal. Drej til 30, tryk, vælg 3 spillere → 3 sektorer med 30 liv.
- [ ] Træk USB ud og sæt det i igen → startskærmen viser `Continue` (valgt) og `New game`. Tryk → samme spil og samme liv.
- [ ] På startskærmen: drej til `New game`, tryk → opsætningen.

## Liv (§3, §4.1)

- [ ] Tryk på en sektor → den får en kant i sin farve, og de andre dæmpes lidt. Tallene kan stadig læses.
- [ ] Drej 3 hak mod uret → `−3` i sæderets farve ved siden af livet. Et tik pr. hak.
- [ ] Vent 2 s → livet falder med 3, og `−3` forsvinder.
- [ ] Drej hurtigt 10 hak → ændringen er præcis 10.
- [ ] Tryk på en anden sektor, mens der står `−3` → ændringen lægges sammen på det første sæde, før det nye vælges (Review Focus 3).
- [ ] Kort tryk på midten i bordvisningen → intet sker.
- [ ] Valget forbliver, også efter 1 minut uden input (ingen timeout).
- [ ] Hvert sæde vender mod sin spiller: toppen af tallene peger ind mod midten.

## Detaljevisning (§4.2, §4.3)

- [ ] Commander 4p: langt tryk på sæde 1 → detaljevisning vendt mod sæde 1, med `poison` og 3 commander-pladser i modstandernes farver. Livet står i midten.
- [ ] Tryk på commanderen fra sæde 2, drej +3, vent 2 s → cmd 3, liv 37, og et dobbeltklik mærkes.
- [ ] Poison kan ikke gå under 0: drej mod uret på 0 → bliver på 0 med et blødt bump.
- [ ] Poison til 10 → sektoren bliver mørkerød, og en lang vibration (ca. 0,4 s) mærkes. Ingen blink.
- [ ] Commander damage 15 fra samme commander → advarselstegn i sektoren på bordet. 21 → mørkerød.
- [ ] Tryk i midten → tilbage til bordet. Åbn igen og vent 5 s uden input → tilbage til bordet.
- [ ] Standard eller Custom: detaljevisningen har kun `poison` (hele ringen).

## Menu og fortryd (§6)

- [ ] Hold midten → ringen fyldes med et tik hvert 0,25 s. Slip efter 0,5 s → intet sker.
- [ ] Hold 1 s → menuen åbner med et kraftigt klik. `Undo` er valgt, og batteriniveauet står nederst.
- [ ] `Undo` → seneste ændring fortrydes. Gentag flere gange → ændringerne fortrydes én ad gangen.
- [ ] `New game` → samme opsætning med startliv, og `Undo` står i midten i 10 s. Tryk → det gamle spil er tilbage.
- [ ] `Brightness`: tryk, drej → lyset ændres med det samme, og der står 1/5–5/5. Tryk → gemt (overlever genstart).
- [ ] `Haptics` → `off` → ingen vibrationer. Slå til igen.
- [ ] `Close` → bordet. Menuen lukker også af sig selv efter 10 s uden input.

## Gemning (§7)

- [ ] Ændr et liv, vent 6 s, træk strømmen → efter genstart og `Continue` er livet ændret.
- [ ] Ændr et liv og træk strømmen inden for 2 s → højst den sidste ændring er tabt.

## Strøm, lys og dvale (§8, §9)

- [ ] På USB: et lyn i midten, og menuen viser `Battery --` med lyn.
- [ ] Ingen input i 3 min → skærmen dæmpes til 30 % (eller den valgte, hvis lavere). Livet kan stadig læses.
- [ ] Drej, mens den er dæmpet → skærmen lyser op, og livet ændres ikke. Drej igen efter 1 s → nu ændres livet (Review Focus 2).
- [ ] Tryk og hold på en sektor, mens den er dæmpet → skærmen vågner, men der vælges ikke noget og åbnes ingen detaljevisning.
- [ ] På USB går skærmen aldrig i dvale (vent 16 min → stadig dæmpet, ikke slukket).
- [ ] På batteri (hvis batterimålingen virker): 15 min → skærmen slukker. Tryk → den tænder, og intet ændres.
- [ ] På batteri: 60 min i dvale → deep sleep. Drej eller tryk → startskærmen med `Continue`.

## Haptik (§11)

- [ ] Tik ved hvert hak, klik ved valg, dobbeltklik ved commander damage, bump ved grænse, kraftigt klik når menuen åbner, lang vibration ved dødelig, tredobbelt klik ved 15 % batteri.
- [ ] Hurtig drejning summer ikke videre efter, at man har sluppet knappen.

## Robusthed (Review Focus 4–5)

- [ ] Flash en ny firmware med et ændret NVS-skema eller slet NVS (`esptool erase_region 0x9000 0x6000`) → enheden starter i opsætningen med standardindstillinger.
- [ ] Vælg sæde 4 i et 4-spillerspil, og start et nyt spil med 2 spillere via `New setup` → intet sæde er valgt, og detaljevisningen viser kun modstandere som commander-kilder.

## Ydelse

- [ ] Drej hurtigt i 5 s: tallet følger med uden mærkbar forsinkelse. Monitoren viser højst få `[ui] langsom frame`-linjer.
