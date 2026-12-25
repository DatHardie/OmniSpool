# OmniSpool

OmniSpool reads and writes the RFID/NFC tags on 3D-printing filament spools: a desktop program
for Windows, Linux and macOS ([tested](docs/test-status.md#computers) on Linux, partly on Windows), plus firmware for a small USB reader you build from a
microcontroller board and an RFID module, or for one with a touch display that works without a PC.

![OmniSpool main window](docs/screenshots/main-window.png)

The [LCDWIKI ES3C40P](docs/hardware/lcdwiki-es3c40p.md) with a touch display works without a PC:

<img src="docs/screenshots/device-start.png" width="200" alt="Display: tag on the reader and what it can do"> <img src="docs/screenshots/device-openspool.png" width="200" alt="Display: OpenSpool form"> <img src="docs/screenshots/device-spoolman.png" width="200" alt="Display: spool in Spoolman linked to the tag">

> **Status:** early development, version 0.0.1, no prebuilt binaries yet. What we have tried on
> real hardware: [test status](docs/test-status.md).
>
> **AI assistance:** OmniSpool is developed with AI assistance (Claude Code). Commits made with it
> are [marked](CONTRIBUTING.md#8-commits-and-pull-requests).

## Features

- **Spoolman**: link a tag to a spool on your [Spoolman](https://github.com/Donkie/Spoolman)
  server and find the spool by its tag
- **OpenSpool**: write and read filament data in the
  [OpenSpool](https://github.com/spuder/OpenSpool) format, with password or permanent lock
- **OpenPrintTag**: write and read material data in the [OpenPrintTag](https://openprinttag.org)
  format on NFC-V tags, with password or permanent lock on ICODE SLIX2
- **TigerTag**: write and read tags compatible with [TigerTag](https://github.com/TigerTag-Project/TigerTag-RFID-Guide), with your own values or as
  TigerTag+ with a product of its database; checks the signature of certified tags
- **Bambu Lab**: read original tags and clone known ones onto magic cards
- **Tag tools**: identify, analyse, reset and clone tags, magic cards included
- **Filament data built in**: 87 manufacturers from SpoolmanDB, 33413 TigerTag products, 9536 Bambu Lab tag dumps
- **Safe writing**: every tag is checked first; what cannot be written is left untouched
- **Reader included**: firmware for 48 boards, flashed from the app; 14 of them need a
  [build of their firmware](docs/building.md#boards-without-a-shipped-image) first
- **USB or Wi-Fi**: readers with an ESP32 or ESP8266 also work [without a cable](docs/getting-started.md#5-use-the-reader-over-wi-fi), firmware updates included
- **Without a PC**: the [LCDWIKI ES3C40P](docs/hardware/lcdwiki-es3c40p.md) with its touch display
  writes, clones and resets tags and lists your spools from Spoolman
- **Command line**: `omnispool-cli` with JSON output for scripts and other programs
- English and German

More is planned, see the [roadmap](ROADMAP.md).

## Supported tags and hardware

| Tag | Spoolman | OpenSpool | OpenPrintTag | TigerTag | Bambu Lab clone |
|---|---|---|---|---|---|
| NTAG213 | ✅ tested with a clone | ✅ tested with a clone, if the data fits | ❌ | ✅ tested with a clone | ❌ |
| NTAG215, NTAG216 | ✅ tested with a clone | ✅ tested with clones | ❌ | ✅ tested with clones | ❌ |
| MIFARE Classic 1K | ☑️ | ✅ | ❌ | ❌ | ❌ |
| Magic card Gen 2/CUID | ✅ | ✅ | ❌ | ❌ | ✅ the AMS can damage it |
| Magic card Gen 4, UFUID, FUID | ☑️ | ☑️ | ❌ | ❌ | ☑️ |
| NFC-V (ISO 15693), e.g. ICODE SLIX2 | ☑️ | ❌ | ✅ tested with an ICODE SLIX2 | ❌ | ❌ |

✅ tested on hardware · ☑️ implemented, not tested · ❌ not possible ·
[all tags](docs/supported-tags.md)

**Reader:** ESP8266, ESP32, Raspberry Pi Pico, Arduino, maker and toolhead boards with one of eight
reader modules: [hardware](docs/hardware/README.md). Tested so far: NodeMCU and Pico with an RC522, ESP32
with a PN532, LCDWIKI ES3C40P with a CLRC663 ([test status](docs/test-status.md#boards-and-readers)).

## Quick start

1. Build OmniSpool as [below](#building) and start it.
2. Pick your board and reader module in the sidebar and [wire](docs/getting-started.md#2-wire-the-reader) them as it shows. An RC522 takes 3.3 V, never 5 V.
3. Pick the port and click **Flash firmware**; OmniSpool connects afterwards.
4. Lay a tag on the reader and open **Diagnostics → Tag info**.

Step by step: [Getting started](docs/getting-started.md).

## Building

With CMake 3.16, a C++ compiler and Qt 6.7 or newer:

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt install path>
cmake --build build
```

CMake downloads everything else. Options and platforms: [Building](docs/building.md).

## Documentation

| You want to | Read |
|---|---|
| get a reader running | [Getting started](docs/getting-started.md) |
| know what each tab does | [User guide](docs/user-guide.md) |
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
  [TigerTag-RFID-Guide](https://github.com/TigerTag-Project/TigerTag-RFID-Guide) (products, brands, materials)
- **Tag formats and knowledge:** [OpenSpool](https://github.com/spuder/OpenSpool),
  [Spoolman](https://github.com/Donkie/Spoolman),
  [RFID Tag Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide) and
  [queengooborg's fork](https://github.com/queengooborg/Bambu-Lab-RFID-Tag-Guide) (Bambu Lab tags),
  [Proxmark3](https://github.com/RfidResearchGroup/proxmark3) (magic cards, NXP signature keys),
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
  [ESP32](https://github.com/espressif/arduino-esp32) with
  [ESP-IDF](https://github.com/espressif/esp-idf), [Pico](https://github.com/earlephilhower/arduino-pico)
  with [Pico SDK](https://github.com/raspberrypi/pico-sdk), [TinyUSB](https://github.com/hathach/tinyusb) and
  [littlefs](https://github.com/littlefs-project/littlefs),
  [STM32](https://github.com/stm32duino/Arduino_Core_STM32); Arduino
  [AVR](https://github.com/arduino/ArduinoCore-avr),
  [megaAVR](https://github.com/arduino/ArduinoCore-megaavr), [SAM](https://github.com/arduino/ArduinoCore-sam),
  [SAMD](https://github.com/arduino/ArduinoCore-samd),
  [Renesas](https://github.com/arduino/ArduinoCore-renesas); Adafruit
  [SAMD](https://github.com/adafruit/ArduinoCore-samd),
  [nRF52](https://github.com/adafruit/Adafruit_nRF52_Arduino); Seeed
  [SAMD](https://github.com/Seeed-Studio/ArduinoCore-samd),
  [nRF52](https://github.com/Seeed-Studio/Adafruit_nRF52_Arduino); [LVGL](https://github.com/lvgl/lvgl)
  with [stb](https://github.com/nothings/stb), [bezier-easing](https://github.com/gre/bezier-easing),
  [Montserrat](https://github.com/JulietaUla/Montserrat) and [Font Awesome 5](https://fontawesome.com), the font
  [Noto Sans](https://github.com/notofonts/latin-greek-cyrillic)
  ([file](https://github.com/notofonts/notofonts.github.io)), [cJSON](https://github.com/DaveGamble/cJSON),
  [FatFs](http://elm-chan.org/fsw/ff/), the SD/MMC driver of [OpenBSD](https://www.openbsd.org/), Espressif's
  [es8311](https://github.com/espressif/esp-bsp/tree/850ee485e9b03c32bc2a2bbc433dbfe98c132a6d/components/es8311)
  and [http_parser](https://github.com/nodejs/http-parser) (LCDWIKI ES3C40P);
  [TF-PSA-Crypto](https://github.com/Mbed-TLS/TF-PSA-Crypto), [wpa_supplicant](https://w1.fi/wpa_supplicant/),
  [lwIP](https://savannah.nongnu.org/projects/lwip/), [TLSF](https://github.com/mattconte/tlsf), Xtensa code of Cadence,
  Espressif's [esp32-wifi-lib](https://github.com/espressif/esp32-wifi-lib),
  [esp-phy-lib](https://github.com/espressif/esp-phy-lib),
  [esp-coex-lib](https://github.com/espressif/esp-coex-lib), [Mbed TLS](https://github.com/Mbed-TLS/mbedtls)
  and the root certificates of Mozilla ([file](https://github.com/espressif/esp-idf/blob/v6.1.1/components/mbedtls/esp_crt_bundle/cacrt_all.pem)
  [converted by curl](https://curl.se/docs/caextract.html)), [BearSSL](https://bearssl.org), [LEAmDNS](https://github.com/LaborEtArs/ESP8266mDNS),
  [mdns](https://github.com/espressif/esp-protocols), [uzlib](https://github.com/pfalcon/uzlib),
  [ESP-Hosted](https://github.com/espressif/esp-hosted-mcu), [protobuf-c](https://github.com/protobuf-c/protobuf-c),
  [NimBLE](https://github.com/espressif/esp-nimble), [TinyCrypt](https://github.com/intel/tinycrypt), [argtable3](https://github.com/argtable/argtable3),
  [esp_cam_sensor_imx](https://github.com/mushBrainDave/esp32-p4-imx-camera) (ESP boards)
- **Flashing:** [esptool](https://github.com/espressif/esptool), [avrdude](https://github.com/avrdudes/avrdude),
  [dfu-util](https://dfu-util.sourceforge.net/) ([Arduino build](https://github.com/arduino/dfu-util),
  [libusb](https://github.com/libusb/libusb)), [BOSSA](https://github.com/shumatech/BOSSA)
  ([Arduino fork](https://github.com/arduino/BOSSA))
- **Testing:** [rp2040js](https://github.com/wokwi/rp2040js), [avr8js](https://github.com/wokwi/avr8js),
  [Espressif's QEMU](https://github.com/espressif/qemu), the Python tools of
  [OpenPrintTag](https://github.com/prusa3d/OpenPrintTag)

## License

[AGPL-3.0-or-later](LICENSE). Third-party components and data keep their own licenses:
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
