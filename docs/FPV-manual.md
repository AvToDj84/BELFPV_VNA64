# BELFPV_VNA64: user manual

**BELFPV_VNA64** is firmware for the **LiteVNA 64** (Zeenko ZN-406, HW 64-0.3.2). It is based on [MafiaVNA64](https://github.com/BUSHA/MafiaVNA64) by BUSHA, which runs on the AetherVNA core. FPV bands only: 868/915 MHz (ELRS), 1.2, 2.4, 3.3 and 5.8 GHz.

> **Status:** the features marked *(new)* have been tested in a host simulator, not yet on the device. Flash at your own risk; see the warnings in the [README](../README.md).

[Nederlands](FPV-handleiding.md) · [Українською](FPV-manual-uk.md)

---

## 1. Controls

| Control | What it does |
|---|---|
| **Jog left / right** | Move through lists; on a measuring screen: previous / next range (or table) |
| **Jog press** (hold right) | Open the selected item; on a measuring screen: **calibrate** |
| **Hold left** | Back to the main menu |
| **Soft keys** (bottom row) | Shown per screen, for example ▼ ▲, PIG, CAL, MENU. The keys are 80 px (14 mm) high, big enough for gloves. |
| **Tap** | Menu items, soft keys, channel cells (trim target) |

The **status bar** at the top shows the screen, the range or table, and the calibration:
- **CAL OK:** calibrated;
- **NO CAL:** not calibrated;
- **CAL+PIG:** calibrated, with a pigtail being taken off (section 7).
- **CAL OLD** *(new)*: the unit's temperature moved since calibrating (more than about 5 °C). Readings at 5.8 GHz may be off: calibrate again once the unit is warm.
- **CAL BAD** *(new)*: the calibration gives impossible readings (|Γ| over 1.15 at 4 or more points: no antenna or cable can reflect more than it gets). Typical after warming up or with a loose standard. Every reading is suspect: calibrate again. In the main menu, Calibrate then says "redo".

## 2. Main menu

<p><img src="screens/menu.png" width="200" alt="Main menu"></p>

1. **Auto: find the band** *(new)*
2. Antenna Check
3. Range
4. Channel table
5. Cable loss
6. Loss / Gain (PORT 2)
7. Calibrate
8. Settings
9. AetherVNA (the full classic VNA interface)

## 3. Ranges and calibration

<p><img src="screens/ranges.png" width="200" alt="Ranges"> <img src="screens/calibrate.png" width="200" alt="Calibration, SHORT step"> <img src="screens/calibrate_done.png" width="200" alt="Calibrated"></p>

| Slot | Range | Channel tables in it |
|---|---|---|
| 0 | All frequencies (0-6300 MHz) | all |
| 1 | 50-1000 MHz | ELRS 868, ELRS 915 *(new)* |
| 2 | 1.00-2.00 GHz | 1.2 GHz |
| 3 | 2.00-4.20 GHz | 2.4 GHz, 3.3 GHz |
| 4 | 4.90-6.30 GHz | 5.8 GHz |
| 5, 6 | custom | depends |

- **Each range has its own calibration**, stored in its own flash slot. It comes back by itself when you choose the range.
- **Calibrate** on the bare SMA port of PORT 1: **OPEN, SHORT, LOAD**, then optionally **THRU** (PORT 1 to PORT 2, needed only for Loss / Gain).
- **Upgrading from upstream:** range 3 was 2.00-4.00 GHz in the original firmware and is 2.00-4.20 GHz here. Calibrate range 3 again after flashing.
- **Wrong part:** if OPEN and SHORT read alike, the wizard refuses and asks you to **REDO OPEN**.

### The calibration kit: why it matters *(read this)*

A VNA does not measure "absolutely". Calibrating measures the VNA's own errors (its internal cables, bridge and mixers) on three known parts, OPEN, SHORT and LOAD, and takes them off every later reading. **The VNA trusts these parts blindly.** A bad standard is baked into the calibration as if it were part of the VNA, and every reading after it is wrong.

Each standard guards a different kind of reading:

| Standard | Guards | When it is bad |
|---|---|---|
| **LOAD** | small reflections: a good antenna, SWR | the SWR of a good antenna is wrong |
| **OPEN + SHORT** | large reflections: cables, pigtails, PIG | Cable loss says **Far end loaded** or the loss is wrong, \|Γ\| over 1 |

A worn or cheap SHORT often still works at 1-2 GHz but not at 5-6 GHz: a pin that barely touches acts like a tiny capacitor, which matters more at higher frequencies. Antenna Check then still looks believable while Cable loss fails. We found exactly this on a real unit: OPEN and SHORT were only 14-40° apart at 5.9 GHz instead of 180°.

**How to spot a bad kit:**
- The status bar shows **CAL BAD** right after a fresh calibration, with the VNA warmed up.
- The wizard says **OPEN and SHORT match**, or *(new)* **SHORT bad > 5.7 GHz** (or a range such as 5.3-6.0 GHz). It checks every point: good parts keep the solved source match |e11| under 0.6; a failing SHORT pushes it far above. **REDO SHORT** measures the SHORT again, **IGNORE** keeps the calibration.
- An open cable or pigtail (nothing on the far end) gives Far end loaded. Check the connector first: a pigtail that is not tight on PORT 1 gives the same message.
- Without a VNA: a multimeter between pin and body reads **0 Ω** on the SHORT, nothing on the OPEN and about **50 Ω** on the LOAD.

**Recommended: Zeenko ZKBC08SM** (3.5 mm male calibration kit). Zeenko also makes the ZN-406 / LiteVNA 64.
- **It fits:** 3.5 mm male mates with the SMA female ports of the VNA. 3.5 mm is the precision form of SMA.
- **It comes with a kit definition** on its label: how each standard really behaves. The OPEN has a little fringing capacitance (C0 about 38 fF, plus C1-C3), about 8° of phase at 5.8 GHz. The SHORT and LOAD are ideal (0 ps, 50 Ω). The **THRU M-M** is a male-male adapter of 79.1 ps. It joins two **female** ends, for example a cable with a female end to PORT 1. It does not fit straight between PORT 1 and PORT 2, which sit side by side: use the pigtails for the THRU step (section 8). The 79.1 ps only changes the phase, not the dB on Loss / Gain.
- Any kit with a published definition is fine; a kit without one, or a loose SHORT/OPEN/LOAD set, is a gamble at 5.8 GHz.

**Enter the kit definition** (once, over the USB console; the calibration wizard uses it). Take the numbers from the label of **your** kit: each kit is measured on its own.

```
calkit open 38.16 -834.54 234.86 -25.14 0
calkit short 0 0 0 0 0
calkit load 50 0 0
calkit thru 79.1
config save
```

Order: open C0 C1 C2 C3 (fF, 1e-27 F/Hz, 1e-36 F/Hz², 1e-45 F/Hz³) and delay (ps); short L0-L3 (pH …) and delay; load R (Ω), L (pH), delay; thru delay (ps). The same fields are in the AetherVNA menu under CALIBRATE → CAL KIT; save with CONFIG → SAVE CONFIG. Then calibrate again.

**Quick check of the whole setup:** put a pigtail of known length on PORT 1, nothing on its far end, and open Cable loss. A good 30 cm pigtail reads OPEN END, about 30 cm and about 0.6 dB at 5.8 GHz. The length checks the phase, a steady loss over the range checks the calibration.

> **Coming from v0.7.1 or older: calibrate every range again.** Those versions stored the phase mirrored: Cable loss gave no length at 4.90-6.30 GHz (*Too long for this range*), PIG did not work there, and +j and -j were swapped. A negative cable length in the AetherVNA screens came from this, not from the calibration kit. SWR was hardly affected. From v0.7.2 the old calibrations are refused.

**Good habits:** warm the VNA up for 15 minutes before calibrating (CAL OLD shows when the temperature moved). Tighten every connector until it stops. Calibrate the range you measure on.

## 4. Auto: find the band *(new)*

<p><img src="screens/auto_scan.png" width="200" alt="Auto searching"> <img src="screens/auto.png" width="200" alt="Auto result: the 5.8 GHz table"></p>

Connect the antenna and choose **Auto**.

1. Auto searches:
   - **All frequencies** if it is calibrated (one coarse sweep);
   - otherwise every calibrated FPV range in turn: 50-1000 MHz, 1-2, 2-4.2 and 4.9-6.3 GHz.
2. The **deepest SWR dip under 3** picks the band. The range is set (and kept), and the **channel table** opens. If no table fits, **Antenna Check** opens instead.
3. The top line shows what was found, for example `AUTO 5.8 GHz · DIP 5790 · ALSO 2410`. **ALSO** names a second dip under SWR 2 in another band (a dual-band antenna). The line disappears at your next key, tap or jog.

Other outcomes:
- **No dip found:** nothing under SWR 3. Check the antenna and the connector.
- **Nothing calibrated:** calibrate All, or one FPV range.
- **Dip at … MHz, calibrate … first:** found on All, but that band's own range is not calibrated. Press **CAL**; after calibrating, Auto searches again by itself.
- **Cancel:** MENU or hold left. The range stays as it was.

## 5. Antenna Check

<p><img src="screens/check.png" width="200" alt="Antenna Check"></p>

- **Best frequency** and its SWR: GOOD up to 1.5, OK up to 2.0, POOR above.
- **WORKS:** the stretches where SWR stays at or under 2.
- **Channel:** the channel nearest the dip.
- **Z at best:** impedance, R + jX.
- **Into the antenna** *(new)*: how much of the power goes into the antenna at the best frequency, e.g. `96 % · −0.18 dB`. This is not "radiated": with one port the VNA cannot see the antenna's own efficiency.
- **Through the pigtail** *(new, with PIG on)*: the share that reaches the antenna through the pigtail (mismatch plus cable loss).
- **Trim advice** (below).
- **Graph** of the SWR over the range.

Status messages:
- **No antenna:** most of the sweep reflects everything. Check the connector and the range.
- **Calibrate first:** this range has no calibration.

## 6. Channel table

<p><img src="screens/channels.png" width="200" alt="5.8 GHz table"> <img src="screens/channels_trim.png" width="200" alt="2.4 GHz table with trim advice"></p>

| Table | Range | Channels |
|---|---|---|
| 5.8 GHz | 4.90-6.30 | A, B, E, F, R, L, X |
| 3.3 GHz | 2.00-4.20 | 2870-4070, 40 MHz apart (CH 1-31) |
| 2.4 GHz | 2.00-4.20 | 2200-2500, 20 MHz apart (CH 1-16) |
| 1.2 GHz | 1.00-2.00 | 1080-1360 |
| 868 MHz *(new)* | 50-1000 | ELRS EU, 863-870 |
| 915 MHz *(new)* | 50-1000 | ELRS FCC, 904-925 |

**Reading the table:**
- Cells are coloured by SWR: green up to 1.5, yellow up to 2.0, red above.
- **BEST CHANNEL** shows the channel, frequency, SWR and *(new)* the % into the antenna.
- The 2nd and 3rd picks are only framed in the grid (their line under the grid made way for the bigger keys). Each is at least 37 MHz (one Raceband step) from the picks before it, so they are real alternatives, not neighbours in the same dip.

**Choosing the table:**
- The table follows the range by itself.
- On a range with several tables (2.00-4.20: 2.4 and 3.3; 50-1000: 868 and 915; All), the **SWR dip** picks the table.
- The jog switches tables by hand only when the range leaves the choice open.

**Trim advice** (for linear antennas: dipole, monopole/whip, ground plane; a biquad only roughly; up to 2.8 GHz):
1. **Tap a channel** to make it the target. Tap it again to go back to the middle of the table.
2. The advice reads **SHORTEN x.x %**, **LENGTHEN x.x %** or **ON TARGET** (within 0.3 %). Cut or add that share of the element length.
3. Other messages:
   - "No SWR dip": no dip under SWR 3;
   - "Dip far from the target: other band?": more than 25 % off;
   - SHORTEN or LENGTHEN without a %: the dip sits at the edge of the sweep.

## 7. Cable loss and the pigtail (PIG) *(PIG is new)*

### Measuring a cable

<p><img src="screens/cable.png" width="200" alt="Cable loss: a 30 cm RG316 pigtail, far end open"></p>

**Keys on the Cable loss screen**

| Key | What it does |
|---|---|
| **▼ ▲** | Previous / next range |
| **VF 0.70 ▸** (tap the CABLE LENGTH block) | Velocity factor: steps through the cable types (see below). The whole length block is the button. |
| **PIG** | Takes this cable as the pigtail; becomes **PIG OFF** while a pigtail is on |
| **MENU** | Back to the main menu (hold the jog right to calibrate) |

**VF = velocity factor** (in Dutch *verkortingsfactor*): how fast the signal travels in the cable, as a fraction of the speed of light. In RG316 it travels at about 70 % of it, so VF = 0.70. The VNA measures the delay through the cable; with VF it turns that into a length: *length = speed of light × VF × delay*. VF changes **only the length shown**, not the loss and not PIG.

| VF | Cables |
|---|---|
| 0.70 | RG316, RG178, semi-rigid (most FPV pigtails) |
| 0.66 | RG58, LMR-100 |
| 0.85 | LMR-200, LMR-240, LMR-400 |
| 1.00 | electrical length (as if it were air) |

A quick check of your calibration: a good open cable shows **OPEN END**, about its real length, and a small loss (a 30 cm RG316 pigtail: about 30 cm, 0.5-0.6 dB at 5.8 GHz).


1. Put the cable on PORT 1 with its **far end open** (or shorted). Choose **Cable loss**.
2. The screen shows:
   - **one-way loss** at the band's frequency, and the % of power that gets through;
   - **OPEN END** or **SHORTED**;
   - the loss across the range. On 4.90-6.30 GHz that includes 5.36 GHz (Lowband 1) and 5.66 GHz (Raceband 1). Green is under 1 dB, yellow 1-3 dB, orange over 3 dB;
   - the **length**, from the delay and the velocity factor. Tap the **CABLE LENGTH** block (the **VF 0.70 ▸** label) to step through RG316/RG178 (0.70), RG58/LMR-100 (0.66), LMR-200/240/400 (0.85) and electrical length (1.00). VF changes only the length shown.
3. "Far end loaded" means an antenna or load is on the end, or the cable is very lossy: no valid reading.

### Test an adapter or pigtail

Put it on PORT 1, leave the far end open and look at **every** line, not only 5.8 GHz: a bad part often fails on a piece of the band. A cheap, short SMA to RP-SMA adapter we tested was fine on 2.4 GHz (0.13 dB) and at 4.91 GHz (0.3 dB) but lost 1.4 dB at 5.36, **2.9 dB at 5.66** (about half the power) and 1.8 dB at 5.8 GHz. A good short adapter stays under about 0.3 dB everywhere. First tighten the connector and measure again: a loose one looks the same.

**Check the length too.** That adapter read 1 cm on 2.4 GHz, which fits, but **8 cm** on 4.90-6.30 GHz. The signal rings inside it near 5.6 GHz, and the VNA takes that delay for length. A length that does not fit the part in your hand, or that changes with the range, means a bad part or a bad contact.

**What fits on what: SMA and RP-SMA.** The threads are the same, only the pin and the hole are swapped. So parts screw together that must not:

| Connector | Outside | Middle | Fits on |
|---|---|---|---|
| SMA male | nut | **pin** | SMA female (PORT 1, PORT 2) |
| SMA female | thread | **hole** | SMA male |
| RP-SMA male | nut | **hole** | RP-SMA female |
| RP-SMA female | thread | **pin** | RP-SMA male |

- **Pin against pin** (SMA male on RP-SMA female): never. It can damage both parts, your calibration kit included.
- **Hole against hole** (RP-SMA male on SMA female): no contact. A good antenna then reads a very high SWR, and a transmitter on it can be damaged.
- The SMA calibration kit does not work on an RP-SMA end. Calibrate on PORT 1 and use PIG if you need to.

An adapter can be taken off with PIG too, alone or together with a pigtail. PIG does not repair a bad one: it takes off length and an even loss, not reflections or a dip.

### PIG: measure the antenna *through* a pigtail

<p><img src="screens/cable_pig_on.png" width="200" alt="PIG pressed: pigtail on"> <img src="screens/check_pig.png" width="200" alt="Antenna Check through the pigtail (CAL+PIG)"></p>

**PIG = pigtail.**
A pigtail makes an antenna look **better** than it is: the reflected signal passes the cable twice and loses twice. PIG measures the pigtail once and then takes it off every reading.

1. Calibrate the range on the bare SMA port, as usual.
2. Put the pigtail (or an SMA to U.FL adapter) on PORT 1 with the **far end open**.
3. On **Cable loss**, press **PIG**. The screen says "Pigtail on", and the status bar shows **CAL+PIG**.
4. Connect the antenna to the far end. **Antenna Check**, the **channel table** and **Auto** now show **the antenna itself**: SWR, best frequency, Z and trim advice.
5. To stop: press **PIG OFF** on Cable loss, or power off. The pigtail is **never kept** over power off.

Rules and limits:
- **Measure the pigtail on the same range as the antenna.** If the antenna's best frequency is more than 50 MHz outside it, Antenna Check shows "Pigtail measured on …" instead of a figure.
- **What the model assumes:** a clean 50 Ω cable (delay, end phase, loss growing with √f). A worn or bad connector is not corrected.
- **PIG refuses** a cable with a load on its end or over about 3 dB of loss ("Far end loaded, or over 3 dB loss"), and one whose phase is not a clean line ("Needs an open or shorted far end").
- **More accurate, rarely practical:** calibrating at the far end itself needs a calibration kit for that connector. PIG is the quick field method.

### U.FL receiver antennas (ELRS)
- **Adapter:** you need an SMA-to-**U.FL jack** adapter (the socket type, as on a receiver board). Two U.FL plugs do not mate.
- **Steps:**
  1. Calibrate the range: 50-1000 MHz for 868/915, 2.00-4.20 GHz for 2.4.
  2. Put the adapter on PORT 1 with the U.FL end open, then press **PIG** on Cable loss.
  3. Click the antenna on and run **Auto** or **Antenna Check**.
- **For 2.4 GHz ELRS:** on the 2.4 table, tap **2440** as the trim target.
- **Hold it right:**
  - keep the antenna 20-30 cm from hands, tables and metal;
  - lay its coax straight. Dipoles without a balun carry current on the coax, so the way you hold it changes the reading. Measure twice, held differently.
- **Adapter wear:** U.FL is rated for about 30 matings. Redo PIG now and then. Replace the adapter when the Cable loss reading gets ragged.

## 8. Loss / Gain (PORT 1 → PORT 2)

<p><img src="screens/loss.png" width="200" alt="Loss / Gain"></p>

For attenuators, filters, cables with connectors on both ends, and amplifiers.

1. **Calibrate with the THRU step:** after LOAD, join PORT 1 and PORT 2 with the cables you will measure with, and press MEASURE. From Loss / Gain, the **THRU** key opens the wizard right at that step.
2. Put the device between the cables. The screen shows:
   - the **mean** loss or gain in dB, and in percent: *15% lost*, *85% gets through*. With less in between than at THRU it says *17% more than at THRU*, for an amplifier *x100 power*;
   - a reading at each table's reference frequency, with the percentage lost: 5800, 1220, 3470, 2440, 868, 915 MHz;
   - a graph.
3. **Floor:** losses beyond the measured floor (10-60 dB) read "over … dB".
4. "Needs the THRU step": this range has no THRU calibration yet.

### The setup with two pigtails

**PORT 1 → pigtail A → female-female coupler → pigtail B → PORT 2**

The THRU works like the tare key on a scale: **whatever sits between the ports during THRU counts as zero.** After that you only see the difference.

| THRU done with | Then between the ports | The screen shows |
|---|---|---|
| A + coupler + B | the same | about **0 dB** |
| A + coupler + B | the same + an attenuator, filter or cable | the loss of that part |
| A + coupler + B | only pigtail A | a "gain": the loss of the coupler and B, taken away |
| only pigtail A | A + coupler + a second cable | the loss of the coupler and that cable |

1. Do THRU with both pigtails and the coupler, every connector tight. The line must be flat at 0 dB.
2. **Test it:** 0 dB right after THRU only compares the setup with itself. Take off the coupler and pigtail B and join the ports with pigtail A alone. With two 30 cm pigtails we measured **+0.7 dB**, fairly even over 4.90-6.30 GHz. That is right: Cable loss gives about 0.55 dB for one pigtail, the coupler adds about 0.1 dB.
3. Put the coupler and B back, check for 0 dB, then open the joint at the coupler and put your part in. Leave the coupler in if it fits.

**Good to know:**
- **Cables cannot amplify.** Gain you cannot explain means the THRU was wrong. In our test one bad THRU, most likely a connector that was not tight, was up to 3.5 dB off near 6 GHz.
- Read the **mean**, not one peak: small reflections make the line wavy. Count on about ±0.3 dB.
- Do THRU again when CAL OLD shows, or when the empty setup is more than 0.2 dB off zero.
- **SMA or RP-SMA?** Look into the female coupler: a hole in the middle is SMA, a pin is **RP-SMA. Do not use that one**: the two pins push against each other and can damage your pigtail.

## 9. Settings

<p><img src="screens/settings.png" width="200" alt="Settings"> <img src="screens/about.png" width="200" alt="About"></p>

- Language: English / Ukrainian.
- Battery.
- About.

## 10. First checks after flashing

1. Calibrate 4.90-6.30 GHz, and check that a good calibration kit is not refused.
2. THRU, then a known 10/20/30 dB SMA attenuator on Loss / Gain.
3. Measure a 5.8 GHz SMA antenna directly. Then measure it through a pigtail with PIG on: SWR within about 0.1 and the dip within about 10 MHz.
4. Run Auto with a 5.8, a 2.4, a 1.2 GHz and an ELRS 868/915 antenna.
5. Open the AetherVNA screen once.

## Credits

- **BELFPV_VNA64** is based on **[MafiaVNA64](https://github.com/BUSHA/MafiaVNA64)** by BUSHA, on the **AetherVNA** core.
- **Cable loss and Loss / Gain:** ported from [NanoVNA-DipStick](https://github.com/HamRadioDude/NanoVNA-DipStick) (HamRadioDude and contributors, GPL-3.0-or-later), adapted to FPV bands.
- **BELFPV_VNA64 adds:**
  - automatic table choice, and the 3.3, 2.4 and ELRS tables;
  - top-3 channels;
  - trim advice;
  - power into the antenna;
  - pigtail correction;
  - Auto.
