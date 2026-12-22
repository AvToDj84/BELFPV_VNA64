# BELFPV_VNA64

Firmware for the **LiteVNA 64** (Zeenko ZN-406, HW 64-0.3.2) for FPV antenna, cable and pigtail checks. It is a fork of **[MafiaVNA64](https://github.com/BUSHA/MafiaVNA64)** by BUSHA, which runs on the **AetherVNA** core. FPV bands only: 868/915 MHz (ELRS), 1.2, 2.4, 3.3 and 5.8 GHz.

**Manual:** [English](docs/FPV-manual.md) · [Nederlands](docs/FPV-handleiding.md) · [Українською](docs/FPV-manual-uk.md)

<p>
<img src="docs/screens/menu.png" width="160" alt="Main menu">
<img src="docs/screens/auto.png" width="160" alt="Auto: the 5.8 GHz table">
<img src="docs/screens/check.png" width="160" alt="Antenna Check">
<img src="docs/screens/channels_trim.png" width="160" alt="2.4 GHz table with trim advice">
</p>
<p>
<img src="docs/screens/cable.png" width="160" alt="Cable loss with VF">

<img src="docs/screens/check_pig.png" width="160" alt="Antenna Check through the pigtail">
<img src="docs/screens/loss.png" width="160" alt="Loss / Gain">
</p>

Screens from the host simulator, with artificial antenna data. Ukrainian screens: [docs/screens/uk](docs/screens/uk).

> **Coming from v0.7.1 or older: calibrate every range again.** Those versions stored the phase mirrored (no cable length or PIG at 4.90-6.30 GHz, +j and -j swapped); v0.7.2 fixes it and refuses the old calibrations.

> **Calibration kit:** most "wrong readings" are a bad calibration standard, not the VNA. A SHORT that fails at 5-6 GHz makes Cable loss say *Far end loaded*, while Antenna Check still looks fine. We recommend a kit with a published kit definition, such as the **Zeenko ZKBC08SM** (3.5 mm male), and entering its definition once. Why and how: [manual, section 3](docs/FPV-manual.md#the-calibration-kit-why-it-matters-read-this) · [handleiding](docs/FPV-handleiding.md#de-kalibratieset-waarom-die-zo-belangrijk-is-lees-dit) · [інструкція](docs/FPV-manual-uk.md).

> **Status:** the features below were tested in a host simulator, not yet on the device. **No warranty. Flash at your own risk.** The warnings of the original README below apply too.

## What BELFPV_VNA64 adds

- **Auto: find the band.** One menu item finds the antenna's band and opens the right channel table.
- **Channel tables:**
  - chosen by the range automatically: on ranges with several tables, the SWR dip picks;
  - tables for 5.8, 3.3, 2.4, 1.2 GHz, and ELRS 868 and 915 MHz;
  - the **3 best channels**, at least 37 MHz apart.
- **Trim advice** for linear antennas up to 2.8 GHz: SHORTEN / LENGTHEN x.x % toward a tapped channel.
- **Power into the antenna**, in % and in dB of mismatch loss.
- **Cable loss** (with VF for RG316/RG178, RG58/LMR-100, LMR-200/240/400) and **Loss / Gain** with a THRU calibration. Both are ported from [NanoVNA-DipStick](https://github.com/HamRadioDude/NanoVNA-DipStick) (GPL-3.0-or-later).
- **Pigtail correction (PIG):** measure a pigtail or an SMA to U.FL adapter once, then measure the antenna as if it sat on the port. This also works for U.FL ELRS receiver antennas.
- **Cable loss (VF):** VF is the **velocity factor** (*verkortingsfactor*): how fast the signal travels in the cable compared with light. It turns the measured delay into a length; it does not change the loss.
- **CAL OLD / CAL BAD** in the status bar: the calibration is stale (the temperature moved) or gives impossible readings (|Γ| over 1.15).
- **SHORT check in the calibration wizard:** every point is checked; a SHORT that fails on part of the range gives "SHORT bad > 5.7 GHz" with REDO SHORT.
- **Big keys for gloves:** the bottom keys are 80 px (14 mm) high. The best frequency is a bit smaller, the 2nd/3rd channel line went, and VF is a tap on the cable-length block.
- **Tactical green** instead of yellow for bars, keys and titles. Yellow stays only as the middle of the SWR scale (1.5-2).
- **Ukrainian** in one font size, to save flash.
- **Fixes:** a crash on a NaN sweep, and a failed THRU step losing the port 1 calibration.
- **Upgrade note:** range 3 is 2.00-4.20 GHz. Calibrate it again after flashing.

Build: as below (`make -C fw`); the binary is `fw/belfpv_vna64.bin`. Releases are built by GitHub Actions with GNU Arm 15.2 when a version tag is pushed.

Flash: take `belfpv_vna64-<version>.bin` from the [Releases](../../releases) and flash it with `bootload_firmware.py`, as described below. The web flasher on vtx.in.ua installs MafiaVNA64, not BELFPV_VNA64.

---

# Original MafiaVNA64 README

# MafiaVNA64

Firmware for the **LiteVNA 64** made for quick FPV antenna checks. English by default, Ukrainian in Settings.

[Українською нижче](#українською) · [Web page with the flasher](https://vtx.in.ua/mafiavna)

**Tested only on the LiteVNA 64 (Zeenko ZN-406), HW version 64-0.3.2.** Other units and versions are not tested.

| Antenna check | Channel table | Ranges and their slots |
|---|---|---|
| ![Antenna check](docs/screens/check.png) | ![Channel table](docs/screens/channels.png) | ![Ranges](docs/screens/ranges.png) |

| Main menu | Calibration | About |
|---|---|---|
| ![Main menu](docs/screens/menu.png) | ![Calibration](docs/screens/calibrate.png) | ![About](docs/screens/about.png) |

*Screenshots from the simulator, the antenna data is artificial.*

## What it does

- **Antenna check:** best frequency, SWR, where the antenna works, a graph.
- **Channels:** the 5.8 GHz table (A, B, E, F, R, L, X) and a 1.2 GHz set, coloured by SWR.
- **Port 1 calibration** (OPEN, SHORT, LOAD) with on-screen guidance. Every range has its own calibration: All frequencies, 50-1000 MHz, 1-2 GHz, 2-4 GHz, 4.90-6.30 GHz and two custom ranges. Each range has its own flash slot, the number shown in front of it in the Ranges list (0 All frequencies, 1 50-1000 MHz, 2 1-2 GHz, 3 2-4 GHz, 4 4.90-6.30 GHz, 5 and 6 the custom ranges). These are the same slots 0-6 as SAVE and RECALL in AetherVNA, so you can RECALL a range's calibration there too. The calibration comes back by itself when you pick the range. The channel tables are calibrated on the range that contains them (slots 4 and 2). Calibrating a range again replaces its slot.
- Two custom ranges, the language and the chosen range are kept over power off.
- The "AetherVNA" item in the main menu switches to the AetherVNA interface; the "MafiaVNA" item there switches back.

## Warning

- Only for the **LiteVNA 64** (Zeenko ZN-406). **Tested on one unit only: HW version 64-0.3.2.** Other units and versions are not tested.
- **No warranty. Flash at your own risk.**
- Saving a calibration or settings writes to flash and **may erase the stock firmware's calibration**.
- Before you go back to the stock firmware, run `config erase` in the console (see [NOTES.md](NOTES.md)).
- This is an independent project. It is not affiliated with Zeenko, AetherSDR or HamRadioDude.

## Flashing

1. Build `fw/mafiavna64.bin` (below), or take it from the [Releases](../../releases).
2. Update mode: power off, hold the jog, power on, release.
3. Write the file with a NanoVNA V2 protocol flasher (`bootload_firmware.py` from [NanoVNA2-firmware](https://github.com/nanovna-v2/NanoVNA2-firmware)):

```sh
python3 bootload_firmware.py -s /dev/cu.usbmodemXXXX -f fw/mafiavna64.bin
```

The firmware never touches the bootloader.

### Web flasher

No Python needed: <https://vtx.in.ua/mafiavna> flashes the newest release from a browser with Web Serial (Chrome, Edge or Opera on a computer). Enter update mode, press "Connect", pick the device, press "Flash". It writes the same bytes as `bootload_firmware.py` (checked by the tests of the web pages). It cannot make a backup: the update mode of the bootloader can only write flash, not read it ([LiteVNA User Guide](https://www.rcscomponents.kiev.ua/datasheets/LiteVNA_User-Guide.pdf), "Register descriptions (DFU mode)"). The pages live in the site repo of vtx.in.ua, not here. They load the firmware from the GitHub Pages of this repo, so a new Release reaches them by itself. The old address <https://busha.github.io/MafiaVNA64/> shows a note with the new one.

A second page, <https://vtx.in.ua/mafiavna/remote> ("Control"), shows the screen of a running device and works it: click the screen to touch it; the arrow keys, Enter and Esc stand in for the jog. It needs a firmware that has the `remote` console command. A firmware that also has `remote screen` sends the picture only when it changes, so the page follows the device closely; an older one is read about once a second.

"Antenna report" on that page reads the measurement behind the screen (`remote data`): the best frequency, SWR, return loss, impedance, where the antenna works, the video channels, an SWR chart and a Smith chart. "Export" saves it all as one HTML file with every point, a CSV and a Touchstone `.s1p` file, and a screenshot of the measurement. You can give the antenna a name; it goes into the report and the file names.

## Building

You need the [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) (tested with 16.2; gcc 8 does not build it).

```sh
make -C fw
```

Screen simulator: `cd sim && ./run.sh` (Linux, `gcc -m32`).

## Українською

Прошивка для **LiteVNA 64**, щоб швидко перевіряти FPV-антени. Англійська мова за замовчуванням, українська в налаштуваннях. [Сторінка з прошивачем](https://vtx.in.ua/mafiavna).

**Перевірено тільки на LiteVNA 64 (Zeenko ZN-406), HW version 64-0.3.2.**

- **Перевірка антени:** найкраща частота, КСХ, де антена працює, графік.
- **Канали:** таблиця 5.8 ГГц (A, B, E, F, R, L, X) і набір 1.2 ГГц, колір за КСХ.
- **Калібрування порту 1** (OPEN, SHORT, LOAD) з підказками. Для кожного діапазону своє калібрування: «Усі частоти», 50-1000 МГц, 1-2 ГГц, 2-4 ГГц, 4.90-6.30 ГГц і два власні. Кожен діапазон має свій слот приладу: це номер перед ним у списку «Діапазони» (0-6). Це ті самі слоти, що SAVE/RECALL в AetherVNA, тож калібрування діапазону можна викликати і там. Калібрування підтягується саме, коли обираєш діапазон. Повторне калібрування діапазону замінює його слот.
- Пункт «AetherVNA» в головному меню перемикає на інтерфейс AetherVNA, а пункт «MafiaVNA» в ньому повертає назад.

**Без жодних гарантій, прошиваєш на свій ризик.** Тільки LiteVNA 64 (Zeenko ZN-406). Перевірено на одному приладі: HW version 64-0.3.2; інші прилади та версії не перевірені. Збереження пише у флеш і може стерти калібрування штатної прошивки; перед поверненням на неї виконай `config erase`. Збірка: `make -C fw`. Прошивка: режим оновлення (вимкни, затисни джойстик, увімкни, відпусти) і `bootload_firmware.py`, як вище.

## Credits

- [**AetherVNA**](https://github.com/aethersdr/AetherVNA), the AetherSDR project (GPL-3.0-or-later): the firmware underneath. Its README: [docs/AetherVNA.md](docs/AetherVNA.md).
- [**NanoVNA-DipStick**](https://github.com/HamRadioDude/NanoVNA-DipStick), HamRadioDude (GPL-3.0-or-later): screen toolkit, fonts, calibration wizard and the idea of the screens.
- [**NanoVNA-D**](https://github.com/DiSlord/NanoVNA-D), DiSlord (GPL-3.0-or-later): 5x7 font, console command formats.

### Changes from AetherVNA (December 2026)

- FPV screens in `fw/dt/`, shown at power-on.
- Port 1 only calibration (`cal_solve1`), re-solved on recall.
- One calibration per range in the flash slots, recalled when the range is picked.
- Settings saved at `0x0807A000`.
- Image limited to the first 256 KB of flash.
- Renamed to MafiaVNA64, including the USB device name.

## License

[GPL-3.0-or-later](LICENSE).

Fonts: Noto Sans (SIL OFL 1.1, [fonts/OFL.txt](fonts/OFL.txt)); Atkinson Hyperlegible (SIL OFL 1.1) and DejaVu Sans (Bitstream Vera license), converted to bitmaps, see [fw/dt/FONTS-LICENSE.md](fw/dt/FONTS-LICENSE.md).
