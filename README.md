# MafiaVNA64

Прошивка для **LiteVNA 64**, щоб швидко перевіряти FPV-антени. Українська мова за замовчуванням, англійська в налаштуваннях.

[English below](#english)

| Перевірка антени | Таблиця каналів | Про прилад |
|---|---|---|
| ![Перевірка антени](docs/screens/check.png) | ![Таблиця каналів](docs/screens/channels.png) | ![Про прилад](docs/screens/about.png) |

*Знімки з симулятора, дані антени штучні.*

## Що вміє

- **Перевірка антени:** найкраща частота, КСХ, де антена працює, графік. Підказка «КОРОТШЕ / ДОВШЕ на N%»: наскільки обрізати або наростити антену (її можна вимкнути в налаштуваннях, пункт «Обрізання»).
- **Канали:** таблиця 5.8 ГГц (A, B, E, F, R, L, X) і набір 1.2 ГГц, колір за КСХ.
- **Калібрування порту 1** (OPEN, SHORT, LOAD) з підказками. Для кожного діапазону своє калібрування: «Усі частоти», 50-1000 МГц, 1-2 ГГц, 2-4 ГГц, 4.90-6.30 ГГц і два власні. Вони лежать у слотах приладу 0-6 (ті самі, що SAVE/RECALL на екрані VNA) і підтягуються самі, коли обираєш діапазон. Таблиці каналів калібруються на діапазоні, що їх містить. Повторне калібрування діапазону замінює його слот; коли вільних слотів нема, стирається найстаріший.
- **Свої діапазони** (два), мова і вибраний діапазон зберігаються після вимкнення.
- Звичайний екран VNA залишається (пункт «Екран VNA»).

## Увага

- Тільки **LiteVNA 64** (Zeenko). Перевірено на одному приладі, апаратна ревізія 2.
- **Без жодних гарантій.** Прошиваєш на свій ризик.
- Збереження калібрування або налаштувань пише у флеш і **може стерти калібрування штатної прошивки**.
- Перед поверненням на штатну прошивку виконай `config erase` у консолі (див. [NOTES.md](NOTES.md)).
- Це незалежний проєкт. Він не пов'язаний із Zeenko, AetherSDR чи HamRadioDude.

## Прошивка

1. Збери `fw/mafiavna64.bin` (нижче).
2. Режим оновлення: вимкни прилад, затисни джойстик, увімкни, відпусти.
3. Запиши файл прошивальником протоколу NanoVNA V2 (`bootload_firmware.py` з [NanoVNA2-firmware](https://github.com/nanovna-v2/NanoVNA2-firmware)):

```sh
python3 bootload_firmware.py -s /dev/cu.usbmodemXXXX -f fw/mafiavna64.bin
```

Завантажувач прошивка не чіпає.

## Збірка

Потрібен [Arm GNU Toolchain](https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads) (перевірено з 16.2; gcc 8 не збирає).

```sh
make -C fw
```

Симулятор екранів: `cd sim && ./run.sh` (Linux, `gcc -m32`).

## English

Firmware for the **LiteVNA 64** made for quick FPV antenna checks: best frequency and SWR, usable ranges, a graph, a "shorten / lengthen by N%" hint, 5.8 GHz (A, B, E, F, R, L, X) and 1.2 GHz channel tables and a guided port 1 calibration. Ukrainian by default, English in Settings. The ordinary VNA screen is still there.

Only for the LiteVNA 64 (tested on one unit, hardware revision 2). **No warranty; flash at your own risk.** Saving writes to flash and may erase the stock firmware's calibration. Not affiliated with Zeenko, AetherSDR or HamRadioDude. Build with `make -C fw`, flash `fw/mafiavna64.bin` with a NanoVNA V2 protocol flasher.

## Подяки / Credits

- [**AetherVNA**](https://github.com/aethersdr/AetherVNA), the AetherSDR project (GPL-3.0-or-later): the firmware underneath. Its README: [docs/AetherVNA.md](docs/AetherVNA.md).
- [**NanoVNA-DipStick**](https://github.com/HamRadioDude/NanoVNA-DipStick), HamRadioDude (GPL-3.0-or-later): screen toolkit, fonts, calibration wizard and the idea of the screens.
- [**NanoVNA-D**](https://github.com/DiSlord/NanoVNA-D), DiSlord (GPL-3.0-or-later): 5x7 font, console command formats.

### Changes from AetherVNA (December 2026)

- FPV screens in `fw/dt/`, shown at power-on.
- Port 1 only calibration (`cal_solve1`), re-solved on recall.
- Settings saved at `0x0807A000`.
- Image limited to the first 256 KB of flash.
- Renamed to MafiaVNA64, including the USB device name.

## Ліцензія / License

[GPL-3.0-or-later](LICENSE).

Fonts: Noto Sans (SIL OFL 1.1, [fonts/OFL.txt](fonts/OFL.txt)); Atkinson Hyperlegible (SIL OFL 1.1) and DejaVu Sans (Bitstream Vera license), converted to bitmaps, see [fw/dt/FONTS-LICENSE.md](fw/dt/FONTS-LICENSE.md).
