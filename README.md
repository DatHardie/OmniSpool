# OmniSpool

OmniSpool reads and writes the RFID/NFC tags on 3D-printing filament spools: a desktop program
for Windows, Linux and macOS ([tested](docs/test-status.md#computers) on Linux, partly on Windows and macOS), plus firmware for a small USB reader you build from a
microcontroller board and an RFID module, or for one with a touch display that works without a PC.

![OmniSpool: page OpenSpool](docs/screenshots/openspool.png)

The [LCDWIKI ES3C40P](docs/hardware/lcdwiki-es3c40p.md) with a touch display works without a PC:

<img src="docs/screenshots/device-start.png" width="200" alt="Display: tag on the reader and what it can do"> <img src="docs/screenshots/device-openspool.png" width="200" alt="Display: OpenSpool form"> <img src="docs/screenshots/device-spoolman.png" width="200" alt="Display: spool in Spoolman linked to the tag">

> **Status:** early development, version 0.0.1, no prebuilt binaries yet. What we have tried on
> real hardware: [test status](docs/test-status.md).
>
> **AI assistance:** OmniSpool is developed with AI assistance (Claude Code). Commits made with it
> are [marked](CONTRIBUTING.md#8-commits-and-pull-requests).

## Features

- **Spoolman**: write and link the tags of the spools on your [Spoolman](https://github.com/Donkie/Spoolman)
  server, find a spool by its tag or create it from the tag, save what is left by weighing
- **OpenSpool**: write and read filament data in the
  [OpenSpool](https://github.com/spuder/OpenSpool) format, with password or permanent lock
- **OpenPrintTag**: write and read material data in the [OpenPrintTag](https://openprinttag.org)
  format on NFC-V tags, with password or permanent lock on ICODE SLIX2
- **TigerTag**: write and read tags compatible with [TigerTag](https://github.com/TigerTag-Project/TigerTag-RFID-Guide), with your own values or as
  TigerTag+ with a product of its database; checks the signature of certified tags
- **Bambu Lab**: read original tags and clone known ones onto magic tags
- **Tag tools**: identify, analyse, reset and clone tags, magic tags included
- **Filament data built in**, newer data from the web: 92 brands from SpoolmanDB, 16516 products of the OpenPrintTag
  database, 33413 TigerTag products, 9599 Bambu Lab tag dumps
- **Safe writing**: every tag is checked first; what cannot be written is left untouched
- **Reader included**: firmware for 25 boards, flashed from the app; the two Arduino Uno R4 need a
  [build of their firmware](docs/building.md#boards-without-a-shipped-image) first
- **USB or Wi-Fi**: readers with an ESP32 or ESP8266 also work [without a cable](docs/getting-started.md#5-use-the-reader-over-wi-fi), firmware updates included
- **Without a PC**: the [LCDWIKI ES3C40P](docs/hardware/lcdwiki-es3c40p.md) with its touch display
  writes, clones and resets tags and lists your spools from Spoolman
- **Command line**: `omnispool-cli` with JSON output for scripts and other programs
- English and German, dark or light

More is planned, see the [roadmap](ROADMAP.md).

## Supported tags and hardware

| Tag | OpenSpool | OpenPrintTag | TigerTag | Bambu Lab |
|---|---|---|---|---|
| NTAG213, 215, 216 | ✅ | ❌ | ✅ | ❌ |
| MIFARE Classic 1K | ✅ | ❌ | ❌ | ❌ |
| Magic Gen 2/CUID | ✅ | ❌ | ❌ | ✅ |
| Magic Gen 4, UFUID, FUID | ☑️ | ❌ | ❌ | ☑️ |
| ICODE SLIX2 (NFC-V) | ❌ | ✅ | ❌ | ❌ |

✅ tested on hardware · ☑️ implemented, not tested · ❌ not possible

Spoolman works with every tag. NTAGs were tested with clones only. The AMS can damage Gen 2/CUID tags.
[All tags and their limits](docs/supported-tags.md)

**Reader:** ESP8266, ESP32, Raspberry Pi Pico, Arduino and toolhead boards with one of eight
reader modules: [hardware](docs/hardware/README.md), [tested so far](docs/test-status.md#boards-and-readers).

## Quick start

1. Build OmniSpool as [below](#building) and start it.
2. Open the reader page at the bottom left, pick your board and reader module and [wire](docs/getting-started.md#2-wire-the-reader) them as it shows. An RC522 takes 3.3 V, never 5 V.
3. Pick the port and click **Flash firmware**; OmniSpool connects afterwards.
4. Lay a tag on the reader and open **Tools → Analyse tag**.

Step by step: [Getting started](docs/getting-started.md).

## Building

With CMake 3.16, a C++ compiler and Qt 6.7 or newer:

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt install path>
cmake --build build
```

The build downloads everything else, the databases included. Options: [Building](docs/building.md).

## Documentation

| You want to | Read |
|---|---|
| get a reader running | [Getting started](docs/getting-started.md) |
| know what each page does | [User guide](docs/user-guide.md) |
| choose tags, a board or a reader module | [Supported tags](docs/supported-tags.md), [Hardware](docs/hardware/README.md) |
| use OmniSpool in scripts | [Command line](docs/CLI.md) |
| change OmniSpool or add a board | [Development](docs/development.md), [Firmware](firmware/README.md) |

Everything else: [docs](docs/README.md), [changelog](CHANGELOG.md).

## Contributing

Bug reports, test results with other hardware and pull requests are welcome; please read
[CONTRIBUTING.md](CONTRIBUTING.md) first.

## Credits and sources

OmniSpool stands on the work of these projects. Thank you!

- **Filament and tag data:** [SpoolmanDB](https://github.com/Donkie/SpoolmanDB) (filaments),
  [Bambu-Lab-RFID-Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library) (tag dumps),
  [Bambu Studio](https://github.com/bambulab/BambuStudio) (filament types, temperatures),
  [OpenPrintTag](https://github.com/prusa3d/OpenPrintTag) (fields, material types and tags, test
  data; read with [PyYAML](https://github.com/yaml/pyyaml)),
  [OpenPrintTag Material Database](https://github.com/OpenPrintTag/openprinttag-database) (brands, products),
  [TigerTag-RFID-Guide](https://github.com/TigerTag-Project/TigerTag-RFID-Guide) (products, brands, materials);
  loaded as described by [Git](https://git-scm.com/docs/gitprotocol-v2) (protocol and
  [pack format](https://git-scm.com/docs/gitformat-pack))
- **Tag formats and knowledge:** [OpenSpool](https://github.com/spuder/OpenSpool),
  [Spoolman](https://github.com/Donkie/Spoolman),
  [RFID Tag Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide) and
  [queengooborg's fork](https://github.com/queengooborg/Bambu-Lab-RFID-Tag-Guide) (Bambu Lab tags),
  [Proxmark3](https://github.com/RfidResearchGroup/proxmark3) (magic tags, NXP signature keys, MIFARE Classic keys),
  [mfoc](https://github.com/nfc-tools/mfoc) (MIFARE Classic keys),
  [OpenPrintTag](https://github.com/prusa3d/OpenPrintTag),
  [TigerTag](https://github.com/TigerTag-Project/TigerTag-RFID-Guide), [ESPHome](https://github.com/esphome/esphome),
  [Snapmaker U1 extended firmware](https://github.com/paxx12-snapmaker-u1/SnapmakerU1-Extended-Firmware),
  [OpenRFID](https://github.com/suchmememanyskill/OpenRFID), [ndeflib](https://github.com/nfcpy/ndeflib)
  (NDEF URI prefixes), data sheets of NXP and ST
- **Reader chips:** [M5Unit-NFC](https://github.com/m5stack/M5Unit-NFC) and
  [M5Utility](https://github.com/m5stack/M5Utility) (MIFARE Classic cipher),
  [ElectronicCats-PN7150](https://github.com/ElectronicCats/ElectronicCats-PN7150) and
  [Happy Hare](https://github.com/moggieuk/Happy-Hare) (PN7150, PN7160)
- **App:** [Qt 6](https://www.qt.io/), [QtKeychain](https://github.com/frankosterfeld/qtkeychain),
  [libsodium](https://github.com/jedisct1/libsodium)
- **Firmware:** Arduino cores for [ESP8266](https://github.com/esp8266/Arduino),
  [ESP32](https://github.com/espressif/arduino-esp32), [Pico](https://github.com/earlephilhower/arduino-pico),
  [AVR](https://github.com/arduino/ArduinoCore-avr),
  [megaAVR](https://github.com/arduino/ArduinoCore-megaavr) and
  [Renesas](https://github.com/arduino/ArduinoCore-renesas); for the LCDWIKI ES3C40P
  [LVGL](https://github.com/lvgl/lvgl), the font [Noto Sans](https://github.com/notofonts/latin-greek-cyrillic) and
  Espressif's [es8311](https://github.com/espressif/esp-bsp/tree/850ee485e9b03c32bc2a2bbc433dbfe98c132a6d/components/es8311).
  What the cores and LVGL contain: [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)
- **Flashing:** [esptool](https://github.com/espressif/esptool), [avrdude](https://github.com/avrdudes/avrdude),
  [dfu-util](https://dfu-util.sourceforge.net/), [BOSSA](https://github.com/shumatech/BOSSA)

## License

[AGPL-3.0-or-later](LICENSE). Third-party components and data keep their own licenses:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
