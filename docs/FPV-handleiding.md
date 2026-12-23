# BELFPV_VNA64: handleiding

**BELFPV_VNA64** is firmware voor de **LiteVNA 64** (Zeenko ZN-406, HW 64-0.3.2). Hij is gebaseerd op [MafiaVNA64](https://github.com/BUSHA/MafiaVNA64) van BUSHA, die draait op de AetherVNA-kern. Alleen FPV-banden: 868/915 MHz (ELRS), 1.2, 2.4, 3.3 en 5.8 GHz.

> **Status:** wat met *(nieuw)* gemarkeerd is, is getest in een simulator op de computer, nog niet op het apparaat. Flashen op eigen risico; zie de waarschuwingen in de [README](../README.md).

Het apparaat toont **Engels** of **Oekraïens** (Settings → Language). Schermteksten staan hier in het Engels.

[English](FPV-manual.md) · [Українською](FPV-manual-uk.md)

---

## 1. Bediening

| Bediening | Wat het doet |
|---|---|
| **Jog links / rechts** | Door lijsten; op een meetscherm: vorig / volgend bereik (of tabel) |
| **Jog indrukken** (rechts vasthouden) | Item openen; op een meetscherm: **kalibreren** |
| **Links vasthouden** | Terug naar het hoofdmenu |
| **Softkeys** (onderste rij) | Per scherm, bijv. ▼ ▲, PIG, CAL, MENU. De toetsen zijn 80 px (14 mm) hoog, groot genoeg voor handschoenen. |
| **Tikken** | Menu-items, softkeys, kanaalcellen (trimdoel) |

De **statusbalk** bovenaan toont het scherm, het bereik of de tabel, en de kalibratie:
- **CAL OK:** gekalibreerd;
- **NO CAL:** niet gekalibreerd;
- **CAL+PIG:** gekalibreerd, en er wordt een pigtail weggerekend (hoofdstuk 7).
- **CAL OLD** *(nieuw)*: de temperatuur van het apparaat is sinds het kalibreren verschoven (meer dan ongeveer 5 °C). Metingen op 5,8 GHz kunnen afwijken: kalibreer opnieuw als het apparaat warm is.
- **CAL BAD** *(nieuw)*: de kalibratie geeft onmogelijke waarden (|Γ| boven 1,15 op 4 of meer punten: geen antenne of kabel kaatst meer terug dan erin gaat). Komt vaak na opwarmen of door een losse standaard. Elke meting is verdacht: kalibreer opnieuw. In het hoofdmenu staat bij Calibrate dan "redo".

## 2. Hoofdmenu

<p><img src="screens/menu.png" width="200" alt="Hoofdmenu"></p>

1. **Auto: find the band** *(nieuw)*
2. Antenna Check
3. Range
4. Channel table
5. Cable loss
6. Loss / Gain (PORT 2)
7. Calibrate
8. Settings
9. AetherVNA (de volledige klassieke VNA-interface)

## 3. Bereiken en kalibratie

<p><img src="screens/ranges.png" width="200" alt="Bereiken"> <img src="screens/calibrate.png" width="200" alt="Kalibratie, stap SHORT"> <img src="screens/calibrate_done.png" width="200" alt="Gekalibreerd"></p>

| Slot | Bereik | Kanaaltabellen erin |
|---|---|---|
| 0 | All frequencies (0-6300 MHz) | alle |
| 1 | 50-1000 MHz | ELRS 868, ELRS 915 *(nieuw)* |
| 2 | 1.00-2.00 GHz | 1.2 GHz |
| 3 | 2.00-4.20 GHz | 2.4 GHz, 3.3 GHz |
| 4 | 4.90-6.30 GHz | 5.8 GHz |
| 5, 6 | eigen bereik | hangt ervan af |

- **Elk bereik heeft zijn eigen kalibratie**, in een eigen flash-slot. Kies je het bereik, dan komt die vanzelf terug.
- **Kalibreer** op de kale SMA-poort van PORT 1: **OPEN, SHORT, LOAD**, daarna eventueel **THRU** (PORT 1 naar PORT 2, alleen nodig voor Loss / Gain).
- **Overstappen van de originele firmware:** bereik 3 was daar 2.00-4.00 GHz en is hier 2.00-4.20 GHz. Kalibreer bereik 3 opnieuw na het flashen.
- **Verkeerd onderdeel:** lijken OPEN en SHORT op elkaar, dan weigert de wizard en vraagt om **REDO OPEN**.

### De kalibratieset: waarom die zo belangrijk is *(lees dit)*

Een VNA meet niet "absoluut". Bij het kalibreren meet hij zijn eigen fouten (interne kabels, brug, mixers) op drie bekende onderdelen, OPEN, SHORT en LOAD, en haalt die daarna van elke meting af. **De VNA vertrouwt die onderdelen blind.** Een slechte standaard wordt in de kalibratie ingebakken alsof hij bij de VNA hoort, en alles wat je daarna meet klopt niet.

Elke standaard bewaakt een ander soort meting:

| Standaard | Bewaakt | Als hij slecht is |
|---|---|---|
| **LOAD** | kleine reflecties: een goede antenne, SWR | de SWR van een goede antenne klopt niet |
| **OPEN + SHORT** | grote reflecties: kabels, pigtails, PIG | Cable loss zegt **Far end loaded** of het verlies klopt niet, \|Γ\| boven 1 |

Een versleten of goedkope SHORT werkt vaak nog op 1-2 GHz maar niet op 5-6 GHz: een pin die net niet goed contact maakt werkt als een minuscule condensator, en die telt zwaarder bij hogere frequenties. Antenna Check ziet er dan nog geloofwaardig uit, terwijl Cable loss faalt. Precies dit vonden we op een echt apparaat: OPEN en SHORT lagen op 5,9 GHz maar 14-40° uit elkaar in plaats van 180°.

**Zo herken je een slechte set:**
- De statusbalk toont **CAL BAD** meteen na een verse kalibratie, met een opgewarmde VNA.
- De wizard zegt **OPEN and SHORT match**, of *(nieuw)* **SHORT bad > 5.7 GHz** (of een stuk zoals 5.3-6.0 GHz). Hij controleert elk punt: goede onderdelen houden de bronaanpassing |e11| onder 0,6; een falende SHORT duwt die ver omhoog. **REDO SHORT** meet de SHORT opnieuw, **IGNORE** houdt de kalibratie.
- Een open kabel of pigtail (niets op het eind) geeft Far end loaded. Controleer eerst de connector: een pigtail die niet goed vastzit op PORT 1 geeft dezelfde melding.
- Zonder VNA: een multimeter tussen pin en huis meet **0 Ω** op de SHORT, niets op de OPEN en ongeveer **50 Ω** op de LOAD.

**Aanbevolen: Zeenko ZKBC08SM** (3,5 mm male kalibratieset). Zeenko maakt ook de ZN-406 / LiteVNA 64.
- **Hij past:** 3,5 mm male past op de SMA-female-poorten van de VNA. 3,5 mm is de precisievorm van SMA.
- **Hij heeft een kit-definitie** op het etiket: hoe elke standaard zich echt gedraagt. De OPEN heeft een klein beetje randcapaciteit (C0 ongeveer 38 fF, plus C1-C3), ongeveer 8° fase op 5,8 GHz. SHORT en LOAD zijn ideaal (0 ps, 50 Ω). De **THRU M-M** is een male-male adapter van 79,1 ps. Die verbindt twee **vrouwelijke** uiteinden, bijvoorbeeld een kabel met een vrouwelijk uiteinde op PORT 1. Hij past niet rechtstreeks tussen PORT 1 en PORT 2, want die zitten naast elkaar: gebruik de pigtails voor de THRU-stap (hoofdstuk 8). De 79,1 ps verandert alleen de fase, niet de dB op Loss / Gain.
- Elke set met een gepubliceerde kit-definitie is goed; een set zonder, of losse SHORT/OPEN/LOAD-dopjes, is op 5,8 GHz een gok.

**Voer de kit-definitie in** (eenmalig, via de USB-console; de kalibratie-wizard gebruikt hem). Neem de getallen van het etiket van **jouw** set: elke set wordt apart gemeten.

```
calkit open 38.16 -834.54 234.86 -25.14 0
calkit short 0 0 0 0 0
calkit load 50 0 0
calkit thru 79.1
config save
```

Volgorde: open C0 C1 C2 C3 (fF, 1e-27 F/Hz, 1e-36 F/Hz², 1e-45 F/Hz³) en delay (ps); short L0-L3 (pH …) en delay; load R (Ω), L (pH), delay; thru delay (ps). Dezelfde velden staan in het AetherVNA-menu onder CALIBRATE → CAL KIT; opslaan met CONFIG → SAVE CONFIG. Kalibreer daarna opnieuw.

**Snelle controle van je hele opstelling:** zet een pigtail met bekende lengte op PORT 1, niets op het andere eind, en open Cable loss. Een goede pigtail van 30 cm toont OPEN END, ongeveer 30 cm en ongeveer 0,6 dB op 5,8 GHz. De lengte controleert de fase, een rustig verlies over het bereik controleert de kalibratie.

> **Kom je van v0.7.1 of ouder: kalibreer elk bereik opnieuw.** Die versies sloegen de fase gespiegeld op: Cable loss gaf geen lengte op 4.90-6.30 GHz (*Too long for this range*), PIG werkte daar niet, en +j en -j waren verwisseld. Een negatieve kabellengte in de AetherVNA-schermen kwam hierdoor, niet door de kalibratieset. SWR had er nauwelijks last van. Vanaf v0.7.2 worden de oude kalibraties geweigerd.

**Goede gewoontes:** laat de VNA 15 minuten opwarmen voor je kalibreert (CAL OLD verschijnt als de temperatuur verschoven is). Draai elke connector aan tot hij stopt. Kalibreer het bereik waarop je meet.

## 4. Auto: de band vinden *(nieuw)*

<p><img src="screens/auto_scan.png" width="200" alt="Auto zoekt"> <img src="screens/auto.png" width="200" alt="Auto-resultaat: de 5.8 GHz-tabel"></p>

Sluit de antenne aan en kies **Auto**.

1. Auto zoekt:
   - op **All frequencies** als dat gekalibreerd is (één grove sweep);
   - anders op elk gekalibreerd FPV-bereik na elkaar: 50-1000 MHz, 1-2, 2-4.2 en 4.9-6.3 GHz.
2. De **diepste SWR-dip onder 3** kiest de band. Het bereik wordt ingesteld (en onthouden), en de **kanaaltabel** gaat open. Past er geen tabel, dan opent **Antenna Check**.
3. De bovenste regel toont wat gevonden is, bijv. `AUTO 5.8 GHz · DIP 5790 · ALSO 2410`. **ALSO** noemt een tweede dip onder SWR 2 in een andere band (een dualband-antenne). De regel verdwijnt bij je volgende toets, tik of jog.

Andere uitkomsten:
- **No dip found:** nergens onder SWR 3. Controleer de antenne en de connector.
- **Nothing calibrated:** kalibreer All, of één FPV-bereik.
- **Dip at … MHz, Calibrate … first:** gevonden op All, maar het eigen bereik van die band is niet gekalibreerd. Druk op **CAL**; na het kalibreren zoekt Auto vanzelf opnieuw.
- **Afbreken:** MENU of links vasthouden. Het bereik blijft zoals het was.

## 5. Antenna Check

<p><img src="screens/check.png" width="200" alt="Antenna Check"></p>

- **Beste frequentie** met de SWR: GOOD tot 1.5, OK tot 2.0, POOR daarboven.
- **WORKS:** de stukken waar de SWR op of onder 2 blijft.
- **Channel:** het kanaal het dichtst bij de dip.
- **Z at best:** de impedantie, R + jX.
- **Into the antenna** *(nieuw)*: hoeveel van het vermogen de antenne in gaat op de beste frequentie, bijv. `96 % · −0.18 dB`. Dat is niet "uitgestraald": met één poort ziet de VNA het rendement van de antenne zelf niet.
- **Through the pigtail** *(nieuw, met PIG aan)*: wat via de pigtail in de antenne komt (aanpassing plus kabelverlies).
- **Trimadvies** (hieronder).
- **Grafiek** van de SWR over het bereik.

Meldingen:
- **No antenna:** bijna de hele sweep kaatst alles terug. Controleer de connector en het bereik.
- **Calibrate first:** dit bereik heeft geen kalibratie.

## 6. Kanaaltabel

<p><img src="screens/channels.png" width="200" alt="5.8 GHz-tabel"> <img src="screens/channels_trim.png" width="200" alt="2.4 GHz-tabel met trimadvies"></p>

| Tabel | Bereik | Kanalen |
|---|---|---|
| 5.8 GHz | 4.90-6.30 | A, B, E, F, R, L, X |
| 3.3 GHz | 2.00-4.20 | 2870-4070, om de 40 MHz (CH 1-31) |
| 2.4 GHz | 2.00-4.20 | 2200-2500, om de 20 MHz (CH 1-16) |
| 1.2 GHz | 1.00-2.00 | 1080-1360 |
| 868 MHz *(nieuw)* | 50-1000 | ELRS EU, 863-870 |
| 915 MHz *(nieuw)* | 50-1000 | ELRS FCC, 904-925 |

**De tabel lezen:**
- De cellen kleuren met de SWR: groen tot 1.5, geel tot 2.0, rood daarboven.
- **BEST CHANNEL** toont kanaal, frequentie, SWR en *(nieuw)* het % dat de antenne in gaat.
- De 2e en 3e keus hebben alleen een kader in de tabel (hun regel onder de tabel maakte plaats voor de grotere toetsen). Elk ligt minstens 37 MHz (één Raceband-stap) van de keuzes ervoor, dus het zijn echte alternatieven, geen buren in dezelfde dip.

**De tabel kiezen:**
- De tabel volgt vanzelf het bereik.
- Op een bereik met meerdere tabellen (2.00-4.20: 2.4 en 3.3; 50-1000: 868 en 915; All) kiest de **SWR-dip** de tabel.
- Met de jog wissel je alleen met de hand als het bereik de keus open laat.

**Trimadvies** (voor lineaire antennes: dipool, monopool/sprietantenne, ground plane; een biquad alleen bij benadering; tot 2.8 GHz):
1. **Tik op een kanaal** om het doel te maken. Tik nog eens om terug te gaan naar het midden van de tabel.
2. Het advies zegt **SHORTEN x.x %**, **LENGTHEN x.x %** of **ON TARGET** (binnen 0,3 %). Haal dat deel van de elementlengte eraf, of zet het erbij.
3. Andere meldingen:
   - "No SWR dip": geen dip onder SWR 3;
   - "Dip far from the target: other band?": meer dan 25 % ernaast;
   - SHORTEN of LENGTHEN zonder %: de dip zit aan de rand van de sweep.

## 7. Kabelverlies en de pigtail (PIG) *(PIG is nieuw)*

### Een kabel meten

<p><img src="screens/cable.png" width="200" alt="Cable loss: een pigtail van 30 cm RG316, uiteinde open"></p>

**Toetsen op het Cable loss-scherm**

| Toets | Wat hij doet |
|---|---|
| **▼ ▲** | Vorig / volgend bereik |
| **VF 0.70 ▸** (tik op het blok CABLE LENGTH) | Verkortingsfactor: wisselt het kabeltype (zie hieronder). Het hele lengteblok is de knop. |
| **PIG** | Neemt deze kabel als pigtail; wordt **PIG OFF** zolang er een pigtail aan staat |
| **MENU** | Terug naar het hoofdmenu (jog rechts vasthouden = kalibreren) |

**VF = velocity factor**, in het Nederlands de *verkortingsfactor*: hoe snel het signaal door de kabel gaat, als deel van de lichtsnelheid. In RG316 gaat het met ongeveer 70 % daarvan, dus VF = 0,70. De VNA meet de looptijd door de kabel en rekent die met VF om naar een lengte: *lengte = lichtsnelheid × VF × looptijd*. VF verandert **alleen de getoonde lengte**, niet het verlies en niet PIG.

| VF | Kabels |
|---|---|
| 0,70 | RG316, RG178, semi-rigid (de meeste FPV-pigtails) |
| 0,66 | RG58, LMR-100 |
| 0,85 | LMR-200, LMR-240, LMR-400 |
| 1,00 | elektrische lengte (alsof het lucht is) |

Snelle controle van je kalibratie: een goede open kabel toont **OPEN END**, ongeveer zijn echte lengte en een klein verlies (een pigtail van 30 cm RG316: ongeveer 30 cm, 0,5-0,6 dB op 5,8 GHz).


1. Zet de kabel op PORT 1 met het **verre eind open** (of kortgesloten). Kies **Cable loss**.
2. Het scherm toont:
   - het **verlies in één richting** op de frequentie van de band, en het % vermogen dat doorkomt;
   - **OPEN END** of **SHORTED**;
   - het verlies over het bereik. Op 4.90-6.30 GHz horen daar 5.36 GHz (Lowband 1) en 5.66 GHz (Raceband 1) bij. Groen is minder dan 1 dB, geel 1-3 dB, oranje meer dan 3 dB;
   - de **lengte**, uit de looptijd en de verkortingsfactor. Tik op het blok **CABLE LENGTH** (het label **VF 0.70 ▸**) om te kiezen tussen RG316/RG178 (0.70), RG58/LMR-100 (0.66), LMR-200/240/400 (0.85) en elektrische lengte (1.00). VF verandert alleen de getoonde lengte.
3. "Far end loaded" betekent een antenne of belasting op het eind, of een kabel met heel veel verlies: geen geldige meting.

### Een koppelstuk of pigtail testen

Zet het op PORT 1, laat het verre eind open en kijk naar **elke** regel, niet alleen naar 5,8 GHz: een slecht onderdeel faalt vaak maar op een stuk van de band. Een goedkoop, kort koppelstuk van SMA naar RP-SMA dat wij testten was goed op 2,4 GHz (0,13 dB) en op 4,91 GHz (0,3 dB), maar verloor 1,4 dB op 5,36, **2,9 dB op 5,66** (ongeveer de helft van het vermogen) en 1,8 dB op 5,8 GHz. Een goed kort koppelstuk blijft overal onder ongeveer 0,3 dB. Draai eerst de connector goed vast en meet opnieuw: een losse connector ziet er hetzelfde uit.

**Kijk ook naar de lengte.** Dat koppelstuk gaf 1 cm op 2,4 GHz, en dat past, maar **8 cm** op 4.90-6.30 GHz. Rond 5,6 GHz zingt het signaal erin rond, en de VNA ziet die vertraging aan voor lengte. Een lengte die niet past bij wat je in je hand hebt, of die verandert met het bereik, wijst op een slecht onderdeel of slecht contact.

**Wat past op wat: SMA en RP-SMA.** De schroefdraad is gelijk, alleen de pin en het gaatje zijn omgewisseld. Je kunt dus delen op elkaar schroeven die niet bij elkaar horen:

| Connector | Buitenkant | Midden | Past op |
|---|---|---|---|
| SMA male | draaimoer | **pin** | SMA female (PORT 1, PORT 2) |
| SMA female | schroefdraad | **gaatje** | SMA male |
| RP-SMA male | draaimoer | **gaatje** | RP-SMA female |
| RP-SMA female | schroefdraad | **pin** | RP-SMA male |

- **Pin tegen pin** (SMA male op RP-SMA female): nooit doen. Beide delen kunnen beschadigen, ook je kalibratieset.
- **Gaatje tegen gaatje** (RP-SMA male op SMA female): geen contact. Een goede antenne toont dan een heel hoge SWR, en een zender die erop zit kan beschadigen.
- De SMA-kalibratieset werkt niet op een RP-SMA-uiteinde. Kalibreer op PORT 1 en gebruik zo nodig PIG.

Ook een koppelstuk kun je met PIG wegrekenen, alleen of samen met een pigtail. PIG repareert geen slecht koppelstuk: het haalt lengte en een gelijkmatig verlies weg, geen terugkaatsing en geen kuil.

### PIG: de antenne meten *door* een pigtail heen

<p><img src="screens/cable_pig_on.png" width="200" alt="PIG ingedrukt: pigtail aan"> <img src="screens/check_pig.png" width="200" alt="Antenna Check door de pigtail heen (CAL+PIG)"></p>

**PIG = pigtail.**
Een pigtail laat een antenne **beter** lijken dan hij is: het teruggekaatste signaal gaat twee keer door de kabel en verliest twee keer. Met PIG meet je de pigtail één keer, en daarna rekent de VNA hem uit elke meting weg.

1. Kalibreer het bereik zoals altijd op de kale SMA-poort.
2. Zet de pigtail (of een SMA-naar-U.FL-adapter) op PORT 1, met het **verre eind open**.
3. Druk op **Cable loss** op **PIG**. Het scherm meldt "Pigtail on", de statusbalk toont **CAL+PIG**.
4. Sluit de antenne aan op het verre eind. **Antenna Check**, de **kanaaltabel** en **Auto** tonen nu **de antenne zelf**: SWR, beste frequentie, Z en trimadvies.
5. Stoppen: **PIG OFF** op Cable loss, of uitzetten. De pigtail wordt **nooit onthouden** na uitzetten.

Regels en grenzen:
- **Meet de pigtail op hetzelfde bereik als de antenne.** Ligt de beste frequentie van de antenne meer dan 50 MHz buiten dat bereik, dan toont Antenna Check "Pigtail measured on …" in plaats van een getal.
- **Wat het model aanneemt:** een schone 50 Ω-kabel (looptijd, fase van het eind, verlies dat groeit met √f). Een versleten of slechte connector wordt niet gecorrigeerd.
- **PIG weigert** een kabel met een belasting op het eind of meer dan ongeveer 3 dB verlies ("Far end loaded, or over 3 dB loss"), en een kabel waarvan de fase geen nette lijn is ("Needs an open or shorted far end").
- **Nauwkeuriger, maar zelden praktisch:** kalibreren op het verre eind zelf vraagt een kalibratieset voor die connector. PIG is de snelle veldmethode.

### U.FL-ontvangerantennes (ELRS)
- **Adapter:** je hebt een SMA-naar-**U.FL-jack**-adapter nodig (het bustype, zoals op een ontvangerprint). Twee U.FL-plugs passen niet op elkaar.
- **Stappen:**
  1. Kalibreer het bereik: 50-1000 MHz voor 868/915, 2.00-4.20 GHz voor 2.4.
  2. Zet de adapter op PORT 1 met de U.FL-kant open, en druk op Cable loss op **PIG**.
  3. Klik de antenne erop en gebruik **Auto** of **Antenna Check**.
- **Voor ELRS 2.4 GHz:** tik in de 2.4-tabel op **2440** als trimdoel.
- **Houd hem goed vast:**
  - houd de antenne 20-30 cm van handen, tafel en metaal;
  - leg het coaxje gestrekt. Over dipolen zonder balun loopt ook stroom over het coaxje, dus hoe je het vasthoudt verandert de meting. Meet twee keer, anders vastgehouden.
- **Slijtage van de adapter:** U.FL kan zo'n 30 keer aan en af. Doe PIG af en toe opnieuw. Wordt de lijn op Cable loss onrustig, vervang dan de adapter.

## 8. Loss / Gain (PORT 1 → PORT 2)

<p><img src="screens/loss.png" width="200" alt="Loss / Gain"></p>

Voor verzwakkers, filters, kabels met aan beide kanten een connector, en versterkers.

1. **Kalibreer met de THRU-stap:** na LOAD verbind je PORT 1 en PORT 2 met de kabels waarmee je gaat meten, en druk je op MEASURE. Vanuit Loss / Gain opent de toets **THRU** de wizard direct bij die stap.
2. Zet het te meten onderdeel tussen de kabels. Het scherm toont:
   - het **gemiddelde** verlies of de versterking in dB, en in procent: *15% lost* (verloren), *85% gets through* (komt door). Zit er minder tussen dan bij de THRU, dan staat er *17% more than at THRU*, bij een versterker *x100 power*;
   - een waarde op de referentiefrequentie van elke tabel, met het percentage verlies: 5800, 1220, 3470, 2440, 868, 915 MHz;
   - een grafiek.
3. **Ondergrens:** verlies voorbij de gemeten ondergrens (10-60 dB) leest "over … dB".
4. "Needs the THRU step": dit bereik heeft nog geen THRU-kalibratie.

### De opstelling met twee pigtails

**PORT 1 → pigtail A → koppelstuk female-female → pigtail B → PORT 2**

De THRU werkt als de tarraknop op een weegschaal: **alles wat tijdens de THRU tussen de poorten zit, telt als nul.** Daarna zie je alleen het verschil.

| THRU gedaan met | Daarna tussen de poorten | Het scherm toont |
|---|---|---|
| A + koppelstuk + B | hetzelfde | ongeveer **0 dB** |
| A + koppelstuk + B | hetzelfde + een verzwakker, filter of kabel | het verlies van dat onderdeel |
| A + koppelstuk + B | alleen pigtail A | een "versterking": het weggehaalde verlies van koppelstuk en B |
| alleen pigtail A | A + koppelstuk + een tweede kabel | het verlies van koppelstuk en die kabel |

1. Doe de THRU met beide pigtails en het koppelstuk, alle connectoren goed vast. De lijn moet vlak op 0 dB liggen.
2. **Test het:** 0 dB direct na de THRU vergelijkt de opstelling alleen met zichzelf. Haal koppelstuk en pigtail B weg en verbind de poorten met alleen pigtail A. Met twee pigtails van 30 cm maten wij **+0,7 dB**, vrij gelijkmatig over 4.90-6.30 GHz. Dat klopt: Cable loss geeft ongeveer 0,55 dB voor één pigtail, het koppelstuk voegt ongeveer 0,1 dB toe.
3. Zet koppelstuk en B terug, controleer op 0 dB, maak de verbinding bij het koppelstuk los en zet je onderdeel ertussen. Laat het koppelstuk zitten als het past.

**Goed om te weten:**
- **Kabels kunnen niet versterken.** Versterking die je niet kunt verklaren betekent dat de THRU fout was. In onze test zat één slechte THRU, waarschijnlijk door een connector die niet goed vastzat, er rond 6 GHz tot 3,5 dB naast.
- Lees het **gemiddelde**, niet één piek: kleine reflecties maken de lijn golvend. Reken op ongeveer ±0,3 dB.
- Doe de THRU opnieuw als CAL OLD verschijnt, of als de lege opstelling meer dan 0,2 dB van nul zit.
- **SMA of RP-SMA?** Kijk in het vrouwelijke koppelstuk: een gaatje in het midden is SMA, een pinnetje is **RP-SMA. Gebruik die niet**: de twee pinnen duwen tegen elkaar en kunnen je pigtail beschadigen.

## 9. Settings

<p><img src="screens/settings.png" width="200" alt="Settings"> <img src="screens/about.png" width="200" alt="About"></p>

- Language: English / Українська.
- Battery.
- About.

## 10. Eerste controles na het flashen

1. Kalibreer 4.90-6.30 GHz, en controleer dat een goede kalibratieset niet geweigerd wordt.
2. Doe THRU, en meet daarna een bekende SMA-verzwakker van 10/20/30 dB op Loss / Gain.
3. Meet een 5.8 GHz-antenne met SMA eerst direct, daarna via een pigtail met PIG aan: SWR binnen ongeveer 0,1 en de dip binnen ongeveer 10 MHz.
4. Probeer Auto met een 5.8-, een 2.4-, een 1.2 GHz- en een ELRS 868/915-antenne.
5. Open één keer het AetherVNA-scherm.

## Credits

- **BELFPV_VNA64** is gebaseerd op **[MafiaVNA64](https://github.com/BUSHA/MafiaVNA64)** van BUSHA, op de **AetherVNA**-kern.
- **Cable loss en Loss / Gain:** overgenomen uit [NanoVNA-DipStick](https://github.com/HamRadioDude/NanoVNA-DipStick) (HamRadioDude en anderen, GPL-3.0-or-later) en aangepast aan de FPV-banden.
- **BELFPV_VNA64 voegt toe:**
  - automatische tabelkeuze, en de tabellen voor 3.3, 2.4 en ELRS;
  - top-3 kanalen;
  - trimadvies;
  - vermogen in de antenne;
  - pigtailcorrectie;
  - Auto.
