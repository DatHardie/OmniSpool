# Third-party notices

OmniSpool is licensed under the GNU Affero General Public License v3.0 or
later (see [LICENSE](LICENSE)). It uses or ships the following third-party
components and data.

| Component | Used in | License |
|---|---|---|
| [Bambu-Lab-RFID-Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library) | `data/bambu_dumps/` (tag dumps, converted by `tools/parsers/bambu.py`) | GPL-3.0 |
| [SpoolmanDB](https://github.com/Donkie/SpoolmanDB) | `data/filament_db.json` (compiled by `tools/parsers/spoolmandb.py`, updated by the program from https://donkie.github.io/SpoolmanDB); reader firmware binary (LCDWIKI ES3C40P), filament list of the screens | MIT |
| [OpenPrintTag](https://github.com/prusa3d/OpenPrintTag) | `data/openprinttag.json` (field tables and lists, compiled by `tools/parsers/openprinttag.py`, built into the program); reader firmware binary (LCDWIKI ES3C40P); `tests/openprinttag/` (test vectors) | MIT |
| [TigerTag-RFID-Guide](https://github.com/TigerTag-Project/TigerTag-RFID-Guide) | `data/tigertag/` (products, brands and materials, compiled by `tools/parsers/tigertag.py`), updated by the program from `database/` there; reader firmware binary (LCDWIKI ES3C40P), names of the screens | CC0-1.0 (`database/`) |
| [ndeflib](https://github.com/nfcpy/ndeflib) | list of NDEF URI prefixes in `firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp`, also in the reader firmware binary (LCDWIKI ES3C40P) | ISC |
| [PyYAML](https://github.com/yaml/pyyaml) | `tools/update_sources.py` for the OpenPrintTag source; not shipped | MIT |
| [Qt 6](https://www.qt.io/) (Core, Gui, Widgets, Network, SerialPort) | Qt app, dynamically linked | LGPL-3.0 |
| [QtKeychain](https://github.com/frankosterfeld/qtkeychain) | Qt app, optional; dynamically linked if installed, else 0.18.0 linked statically | BSD-3-Clause |
| [libsodium](https://github.com/jedisct1/libsodium) | Qt app, optional; dynamically linked if installed or on Windows, else 1.0.22 linked statically; reader firmware binary (LCDWIKI ES3C40P), 1.0.22 from the Arduino core for ESP32, saved passwords | ISC |
| [Bambu Studio](https://github.com/bambulab/BambuStudio) | filament type list and default nozzle temperatures in `firmware/libraries/OmniSpoolCore/src/OscOpenSpool.cpp`, also in the reader firmware binary (LCDWIKI ES3C40P) | AGPL-3.0 |
| [ESP8266 Arduino core](https://github.com/esp8266/Arduino) 3.1.2 | reader firmware binary (ESP8266) | LGPL-2.1; its boot loader eboot BSD-3-Clause, © 2015-2016 Ivan Grokhotkov |
| [uzlib](https://github.com/pfalcon/uzlib) (in the boot loader of the ESP8266 core and in the update stage of arduino-pico) | reader firmware binary (ESP8266, RP2040, RP2350) | Zlib; parts MIT |
| [LEAmDNS](https://github.com/LaborEtArs/ESP8266mDNS) (library ESP8266mDNS of the ESP8266 core) | reader firmware binary (ESP8266): found in the network | MIT, © 2018 LaborEtArs; `ESP8266mDNS.h` LGPL-2.1 |
| [BearSSL](https://bearssl.org/) (in the ESP8266 core) | reader firmware binary (ESP8266): SHA-256 and HTTPS | MIT, © 2016 Thomas Pornin |
| [Arduino core for ESP32](https://github.com/espressif/arduino-esp32) 4.0.0 | reader firmware binary (ESP32 family) | LGPL-2.1 |
| [ESP-IDF](https://github.com/espressif/esp-idf) v6.1.1 and Espressif's components esp_diagnostics 1.3.4, [mdns](https://github.com/espressif/esp-protocols) 1.15.1, network_provisioning 1.4.0 and json_generator 2.1.0 (boot loader and libraries precompiled in the Arduino core for ESP32) | reader firmware binary (ESP32 family) | Apache-2.0; third-party parts see below |
| [TLSF](https://github.com/mattconte/tlsf) (in ESP-IDF) | reader firmware binary (ESP32 family), memory allocator | BSD-3-Clause, © 2006-2016 Matthew Conte |
| Xtensa HAL and interrupt code of Cadence Design Systems (in ESP-IDF) | reader firmware binary (ESP32, ESP32-S2, ESP32-S3, LCDWIKI ES3C40P) | MIT, © 1999-2019 Cadence Design Systems, Inc. |
| [arduino-pico](https://github.com/earlephilhower/arduino-pico) 6.5.0 | reader firmware binary (RP2040, RP2350) | LGPL-2.1 |
| [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk) 2.3.1 (in arduino-pico) | reader firmware binary (RP2040, RP2350) | BSD-3-Clause |
| [TinyUSB](https://github.com/hathach/tinyusb) 0.18.0 (in the Pico SDK) | reader firmware binary (RP2040, RP2350), USB port | MIT |
| [littlefs](https://github.com/littlefs-project/littlefs) 2.11 (in the update stage of arduino-pico) | reader firmware binary (RP2040, RP2350) | BSD-3-Clause, © 2022 The littlefs authors, © 2017 Arm Limited |
| Arduino cores for [AVR](https://github.com/arduino/ArduinoCore-avr) 1.8.8, [megaAVR](https://github.com/arduino/ArduinoCore-megaavr) 1.8.8, [SAM](https://github.com/arduino/ArduinoCore-sam) 1.6.12, [SAMD](https://github.com/arduino/ArduinoCore-samd) 1.8.14 | reader firmware binary (Arduino boards) | LGPL-2.1; parts see below |
| Adafruit cores for [SAMD](https://github.com/adafruit/ArduinoCore-samd) 1.7.17 and [nRF52](https://github.com/adafruit/Adafruit_nRF52_Arduino) 1.7.0, Seeed cores for [SAMD](https://github.com/Seeed-Studio/ArduinoCore-samd) 1.8.6 and [nRF52](https://github.com/Seeed-Studio/Adafruit_nRF52_Arduino) 1.1.13 | reader firmware binary (maker boards) | LGPL-2.1; parts see below |
| [esptool](https://github.com/espressif/esptool) 5.7.0 | release binary shipped next to the app for "Flash firmware" (separate program) | GPL-2.0-or-later |
| [avrdude](https://github.com/avrdudes/avrdude) 8.3 | release binary shipped next to the app for "Flash firmware" (separate program) | GPL-2.0-or-later |
| [dfu-util](https://dfu-util.sourceforge.net/) 0.11, build [arduino/dfu-util](https://github.com/arduino/dfu-util) v0.11-arduino6 with [libusb](https://github.com/libusb/libusb) 1.0.30 | release binary shipped next to the app for "Flash firmware" (separate program) | GPL-2.0-or-later; libusb LGPL-2.1-or-later |
| [BOSSA](https://github.com/shumatech/BOSSA) (bossac), fork [arduino/BOSSA](https://github.com/arduino/BOSSA) 1.9.1-arduino7 | release binary shipped next to the app for "Flash firmware" (separate program) | BSD-3-Clause |
| [LVGL](https://github.com/lvgl/lvgl) 9.6.1 with its built-in fonts (Montserrat, Font Awesome 5 symbols) and TinyTTF ([stb_truetype](https://github.com/nothings/stb) 1.26, stb_rect_pack 1.01) | reader firmware binary (LCDWIKI ES3C40P), display and touch | MIT; fonts OFL-1.1 (Montserrat, Font Awesome 5); bezier-easing in it MIT; stb_truetype and stb_rect_pack MIT or public domain, changes of the htcw fork MIT |
| [es8311](https://github.com/espressif/esp-bsp/tree/850ee485e9b03c32bc2a2bbc433dbfe98c132a6d/components/es8311) of Espressif (esp-bsp) | register values of the audio codec in `firmware/libraries/OmniSpoolDevice/src/port/OsdAudio.cpp`; reader firmware binary (LCDWIKI ES3C40P), tones | Apache-2.0, © Espressif Systems (Shanghai) CO LTD |
| [cJSON](https://github.com/DaveGamble/cJSON) 1.7.19 (in the Arduino core for ESP32) | reader firmware binary (LCDWIKI ES3C40P), replies of the reader for the screens | MIT |
| [TF-PSA-Crypto](https://github.com/Mbed-TLS/TF-PSA-Crypto) 1.1.1 (in ESP-IDF) | reader firmware binary (ESP32 family); LCDWIKI ES3C40P: also keys of Bambu Lab tags | Apache-2.0 or GPL-2.0-or-later, used under Apache-2.0 |
| [FatFs](http://elm-chan.org/fsw/ff/) R0.16 and the SD/MMC driver derived from [OpenBSD](https://www.openbsd.org/) (both in ESP-IDF) | reader firmware binary (LCDWIKI ES3C40P), microSD card; the driver also in ESP32-P4, link to its Wi-Fi chip | FatFs license (BSD style); ISC |
| Wi-Fi libraries of Espressif ([esp32-wifi-lib](https://github.com/espressif/esp32-wifi-lib), [esp-phy-lib](https://github.com/espressif/esp-phy-lib), [esp-coex-lib](https://github.com/espressif/esp-coex-lib)), [wpa_supplicant](https://w1.fi/wpa_supplicant/) and [lwIP](https://savannah.nongnu.org/projects/lwip/) (all in ESP-IDF) | reader firmware binary (LCDWIKI ES3C40P; ESP32 family except ESP32-H2), Wi-Fi | Apache-2.0; wpa_supplicant and lwIP BSD-3-Clause |
| [http_parser](https://github.com/nodejs/http-parser) 2.7.0 (in ESP-IDF) | reader firmware binary (LCDWIKI ES3C40P), requests to Spoolman and for the TigerTag products | MIT |
| [Mbed TLS](https://github.com/Mbed-TLS/mbedtls) 4.1.1 (in ESP-IDF) | reader firmware binary (LCDWIKI ES3C40P; ESP32 family except ESP32-H2), HTTPS | Apache-2.0 or GPL-2.0-or-later, used under Apache-2.0 |
| [ESP-Hosted](https://github.com/espressif/esp-hosted-mcu) with [protobuf-c](https://github.com/protobuf-c/protobuf-c), [NimBLE](https://github.com/espressif/esp-nimble) with [TinyCrypt](https://github.com/intel/tinycrypt) (in the Arduino core for ESP32) | reader firmware binary (ESP32-P4), Wi-Fi through a second chip | Apache-2.0; protobuf-c BSD-2-Clause; TinyCrypt BSD-3-Clause, micro-ecc in it BSD-2-Clause |
| [argtable3](https://github.com/argtable/argtable3) with code of NetBSD, Tcl and The Better String Library (in ESP-IDF, not used) | reader firmware binary (ESP32-P4) | BSD-3-Clause; NetBSD BSD-2-Clause; Tcl license |
| [esp_cam_sensor_imx](https://github.com/mushBrainDave/esp32-p4-imx-camera) 0.4.0 of David Swanson and contributors (precompiled in the Arduino core for ESP32, not used) | reader firmware binary (ESP32-P4) | Apache-2.0 |
| Root certificates of Mozilla, [converted by curl](https://curl.se/docs/caextract.html), as [cacrt_all.pem](https://github.com/espressif/esp-idf/blob/v6.1.1/components/mbedtls/esp_crt_bundle/cacrt_all.pem) of 2026-02-11 in ESP-IDF v6.1.1 | reader firmware binary (LCDWIKI ES3C40P; ESP32 family except ESP32-H2), names and keys of the authorities for HTTPS | MPL-2.0 |
| [Noto Sans](https://github.com/notofonts/latin-greek-cyrillic) 2.015, Regular, unhinted (file from [notofonts.github.io](https://github.com/notofonts/notofonts.github.io), downloaded when building) | reader firmware binary (LCDWIKI ES3C40P), screen font | OFL-1.1 |
| [M5Unit-NFC](https://github.com/m5stack/M5Unit-NFC) 0.2.0 and [M5Utility](https://github.com/m5stack/M5Utility) 0.3.1 | MIFARE Classic Crypto1 in `firmware/libraries/OmniSpoolReaders/src/OsrCrypto1.cpp` (adapted), reader firmware binary | MIT |

## Bambu-Lab-RFID-Library

The Bambu Lab tag dumps in `data/bambu_dumps/` are converted from the collection
by queengooborg and contributors, published under the GNU General Public
License v3.0. The conversion keeps only the UID and the 64 data blocks of
each dump (`hf-mf-<UID>-dump.json` → `<UID>.json`) and adds `index.json`.
Source: https://github.com/queengooborg/Bambu-Lab-RFID-Library

## SpoolmanDB

`data/filament_db.json` is compiled from the SpoolmanDB manufacturer files
(`filaments/*.json`). The pinned commits of all data sources are listed in
`data/sources.json`. `firmware/libraries/OmniSpoolDevice/src/data/OsdFilamentData.cpp`
is generated from this file.

```
MIT License

Copyright (c) 2024 Donkie

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## OpenPrintTag

`data/openprinttag.json` is compiled from the field and list files of the
OpenPrintTag specification (`data/*.yaml`);
`firmware/libraries/OmniSpoolDevice/src/data/OsdOpenPrintTagData.cpp` is
generated from this file. `tests/openprinttag/` holds the
test vectors of `tests/encode_decode/`, the YAML files converted to JSON,
with the license text. The pinned commit is listed in `data/sources.json`.

```
Copyright 2025 PRUSA RESEARCH A.S.

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

## ndeflib

The list of URI prefixes in `firmware/libraries/OmniSpoolCore/src/OscOpenPrintTag.cpp`
follows `src/ndef/uri.py` of ndeflib (commit 2afb429).

```
ISC License

Copyright (c) 2016, Stephen Tiedemann <stephen.tiedemann@gmail.com>

Permission to use, copy, modify, and/or distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
```

## Qt 6

The Qt app links dynamically against Qt 6, used under the GNU Lesser General
Public License v3.0. Binary releases that bundle the Qt libraries must ship
the LGPL-3.0 text and point to the Qt source code
(https://download.qt.io/official_releases/qt/). The Qt libraries can be
replaced by the user.

## QtKeychain

Optional: stores the NTAG passwords in the system keychain.
Copyright (C) 2011-2015 Frank Osterfeld and contributors.
Source: https://github.com/frankosterfeld/qtkeychain

```
Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions
are met:

1. Redistributions of source code must retain the above copyright
   notice, this list of conditions and the following disclaimer.
2. Redistributions in binary form must reproduce the above copyright
   notice, this list of conditions and the following disclaimer in the
   documentation and/or other materials provided with the distribution.
3. The name of the author may not be used to
   endorse or promote products derived from this software without
   specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## libsodium

Optional: encrypted export of the NTAG passwords (Argon2id,
XChaCha20-Poly1305). LCDWIKI ES3C40P: saved Wi-Fi, Spoolman
and tag passwords, export files of tag passwords. Its Argon2 code
is by Daniel Dinu and Dmitry Khovratovich, CC0 1.0.
Source: https://github.com/jedisct1/libsodium

```
ISC License

Copyright (c) 2013-2026
Frank Denis <j at pureftpd dot org>

Permission to use, copy, modify, and/or distribute this software for any
purpose with or without fee is hereby granted, provided that the above
copyright notice and this permission notice appear in all copies.

THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES
WITH REGARD TO THIS SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF
MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN
ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.
```

## Bambu Studio

The list of filament types offered in the OpenSpool tab follows the
`filament_type` option in Bambu Studio's `src/libslic3r/PrintConfig.cpp`, the
default nozzle temperature ranges follow the Bambu base filament profiles
(`resources/profiles/BBL/filament`), both as of 2026-12-03. Only these
names and numbers are used, no code was copied. Bambu Studio is licensed
under the GNU Affero General Public License v3.0.

## Reader firmware images

`firmware/images` holds the built reader firmware. Its source is this
repository (`firmware/`) and the Arduino cores in the versions above; the
build is `cmake/build_firmware.cmake`. `firmware/images/licenses/` holds the
license texts of the parts:

| Images | Parts | License texts |
|---|---|---|
| all | Arduino cores and their libraries | `LGPL-2.1.txt` |
| all except AVR and megaAVR | C library newlib or picolibc | `newlib.txt`, `picolibc.txt` |
| all | runtime libraries of GCC (GPL-3.0-or-later with the GCC Runtime Library Exception): libgcc, in `esp8266_*` and `esp32*` also libstdc++ | `GCC-runtime-exception.txt` |
| all except AVR and megaAVR | MIFARE Classic cipher adapted from M5Unit-NFC and M5Utility | `M5Stack.txt` |
| `esp8266_*` | Espressif SDK, lwIP, umm_malloc, BearSSL, LEAmDNS, boot loader eboot with uzlib | `ESP8266-SDK.txt`, `lwIP.txt`, `umm_malloc.txt`, `BearSSL.txt`, `LEAmDNS.txt`, `eboot.txt`, `uzlib.txt` |
| `esp32*` | ESP-IDF, FreeRTOS, TF-PSA-Crypto, memory allocator TLSF; `esp32`, `esp32s2`, `esp32s3` and `esp32s3_lcdwiki_es3c40p` also Xtensa code of Cadence | `Apache-2.0.txt`, `FreeRTOS.txt`, `TLSF.txt`, `Xtensa.txt`; more in the section below |
| `esp32*` except `esp32h2` | Wi-Fi libraries, mdns, wpa_supplicant, lwIP, Mbed TLS, root certificates of Mozilla | `Apache-2.0.txt`, `wpa_supplicant.txt`, `lwIP.txt`, `MPL-2.0.txt` |
| `esp32p4` | ESP-Hosted, protobuf-c, NimBLE, TinyCrypt, SD/MMC driver, argtable3 | `Apache-2.0.txt`, `protobuf-c.txt`, `NimBLE.txt`, `TinyCrypt.txt`, `sdmmc.txt`, `argtable3.txt` |
| `rp2040*`, `rp2350` | Raspberry Pi Pico SDK, TinyUSB, update stage of arduino-pico with littlefs and uzlib | `Pico-SDK.txt`, `TinyUSB.txt`, `LittleFS.txt`, `uzlib.txt` |
| `avr`, `atmega*` | avr-libc, USB code of the core (`atmega32u4`) | `avr-libc.txt`, `USBCore.txt` |
| `samd*` | CMSIS, device files, USB code of the core, Adafruit_ZeroDMA | `CMSIS.txt`, `Apache-2.0.txt`, `Atmel-ASF.txt`, `USBCore.txt`, `Adafruit_ZeroDMA.txt` |
| `sam3x8e` | CMSIS, libsam, USB code of the core | `CMSIS.txt`, `Atmel-SAM.txt`, `USBCore.txt` |
| `nrf52840_*` | nrfx, SoftDevice API headers, FreeRTOS, CMSIS, TinyUSB | `nrfx.txt`, `Nordic-SoftDevice-API.txt`, `FreeRTOS.txt`, `Apache-2.0.txt`, `TinyUSB.txt` |
| `esp32s3_lcdwiki_es3c40p` | LVGL 9.6.1 with bezier-easing, TinyTTF (stb_truetype, stb_rect_pack), fonts Montserrat, Font Awesome 5 and Noto Sans, Preferences library of the core, cJSON, filament data of SpoolmanDB, field tables of OpenPrintTag, URI prefixes of ndeflib, FatFs, SD/MMC driver, Wi-Fi libraries, wpa_supplicant, lwIP, libsodium, http_parser, Mbed TLS, root certificates of Mozilla, register values of es8311 | `LVGL.txt`, `bezier-easing.txt`, `stb.txt`, `Montserrat-OFL.txt`, `FontAwesome5.txt`, `NotoSans-OFL.txt`, `cJSON.txt`, `Apache-2.0.txt`, `SpoolmanDB.txt`, `OpenPrintTag.txt`, `ndeflib.txt`, `FatFs.txt`, `sdmmc.txt`, `wpa_supplicant.txt`, `lwIP.txt`, `libsodium.txt`, `http_parser.txt`, `MPL-2.0.txt` |

No images for:

- **Arduino UNO R4**: the Renesas FSP files in the Arduino core 1.6.0 "may
  only be used with products of Renesas" and grant no license to
  redistribute.
- **STM32 boards**: the USB device library in the STM32 core 3.1.0 (ST
  SLA0044, section 5) must not be redistributed in a way that subjects it to
  open source terms; the reader firmware is AGPL-3.0-or-later.

## ESP8266 Arduino core

The reader firmware is built with the ESP8266 Arduino core, licensed under
the GNU Lesser General Public License v2.1.
Source: https://github.com/esp8266/Arduino

## Arduino core for ESP32 and ESP-IDF

The reader firmware for the ESP32 family is built with the Arduino core for
ESP32, licensed under the GNU Lesser General Public License v2.1, and the
ESP-IDF boot loader and libraries precompiled in it, licensed under the
Apache License 2.0. ESP-IDF lists the licenses of the third-party
components it can put into a firmware in `docs/en/COPYRIGHT.rst`.
Sources: https://github.com/espressif/arduino-esp32,
https://github.com/espressif/esp-idf

## arduino-pico, Raspberry Pi Pico SDK and TinyUSB

The reader firmware for the RP2040 and RP2350 is built with arduino-pico,
licensed under the GNU Lesser General Public License v2.1. It contains the
Raspberry Pi Pico SDK and TinyUSB, which arduino-pico bundles, and its update
stage with littlefs and uzlib (`firmware/images/licenses/LittleFS.txt`, `uzlib.txt`).
Sources: https://github.com/earlephilhower/arduino-pico,
https://github.com/raspberrypi/pico-sdk, https://github.com/hathach/tinyusb,
https://github.com/littlefs-project/littlefs

Raspberry Pi Pico SDK:

```
Copyright 2020 (c) 2020 Raspberry Pi (Trading) Ltd.

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the
following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following
   disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following
   disclaimer in the documentation and/or other materials provided with the distribution.

3. Neither the name of the copyright holder nor the names of its contributors may be used to endorse or promote products
   derived from this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES,
INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR
SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

TinyUSB:

```
The MIT License (MIT)

Copyright (c) 2018, hathach (tinyusb.org)

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in
all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
THE SOFTWARE.
```

## esptool

"Flash firmware" runs esptool as a separate program. The build downloads
Espressif's release binary of esptool 5.7.0 and ships it unchanged, with its
`LICENSE` (GNU General Public License v2.0 or later), in `esptool/` next to
the app. The binary is built with PyInstaller and contains Python 3.13 and
esptool's Python dependencies, among them
[esp-pylib](https://github.com/espressif/esp-pylib) (Apache-2.0) and the
flasher stub from [esp-flasher-stub](https://github.com/espressif/esp-flasher-stub)
(Apache-2.0).
Source of this version: https://github.com/espressif/esptool/tree/v5.7.0

## avrdude, dfu-util, bossac

"Flash firmware" runs these as separate programs for the Arduino boards. The
build downloads their release binaries unchanged and adds the license texts
from their sources: avrdude 8.3 (`COPYING`, GPL-2.0-or-later), dfu-util
0.11-arduino6 (`COPYING`, GPL-2.0-or-later, statically linked with libusb
1.0.30: `COPYING.libusb`, LGPL-2.1-or-later) and bossac 1.9.1-arduino7
(`LICENSE`, BSD-3-Clause).
Sources of these versions: https://github.com/avrdudes/avrdude/tree/v8.3,
https://github.com/arduino/dfu-util/tree/v0.11-arduino6 (upstream commit
f9a537c93935d9d536b5ea29b54a226160b2b111 of
https://sourceforge.net/p/dfu-util/dfu-util/, libusb
https://github.com/libusb/libusb/tree/v1.0.30),
https://github.com/arduino/BOSSA/tree/1.9.1-arduino7

## M5Unit-NFC and M5Utility

`OsrCrypto1.h` and `OsrCrypto1.cpp` (MIFARE Classic Crypto1 for reader
chips without it) are adapted from `src/nfc/crypto/mifare_classic_crypto1.hpp`
of M5Unit-NFC 0.2.0 and `src/m5_utility/lfsr.hpp` of M5Utility 0.3.1: the
48-bit shift register with its taps and the filter functions, rewritten
without templates and the standard library.
Sources: https://github.com/m5stack/M5Unit-NFC, https://github.com/m5stack/M5Utility

```
MIT License

Copyright (c) 2025 M5Stack Technology CO LTD
Copyright (c) 2024 M5Stack Technology CO LTD

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

The tests in `tests/tst_st25r3916.cpp` check the cipher against four
recorded authentications from the self-test of
[Proxmark3](https://github.com/RfidResearchGroup/proxmark3)
(`tools/pm3_tests.sh`, lines 329 to 332, commit a40cdad; GPL-3.0-or-later).
Only these numbers are used, no code.

The search for magic cards in the reader firmware follows the frames and answers that Proxmark3 documents
(`armsrc/mifarecmd.c` and `doc/magic_cards_notes.md`, commit b1dbc19a). Only these facts are used, no code.

## Bambu key derivation

The app and the screens of the LCDWIKI ES3C40P derive Bambu Lab tag keys with HKDF-SHA256 as documented by the
[Bambu Research Group RFID Tag Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide)
(`deriveKeys.py`). The HKDF is our own code
(`firmware/libraries/OmniSpoolCore/src/OscHkdf.cpp`), HMAC-SHA256 comes from Qt and, on the board, from
TF-PSA-Crypto. Only the publicly documented parameters (master key, info
string) are used, no code was copied. That repository has no license.

## MIFARE Classic keys

The key list of the firmware command `scan` (`KEYS` in `firmware/OmniSpool/OmniSpool.ino`) holds the default keys of
[mfoc](https://github.com/nfc-tools/mfoc) (`src/mfoc.c`, lines 97 to 109, commit a5a4c918; GPL-2.0-or-later) and four
keys of the [Proxmark3](https://github.com/RfidResearchGroup/proxmark3) dictionary
(`client/dictionaries/mfc_default_keys.dic`, commit de2aaa48; GPL-3.0-or-later). Only these numbers are used, no code.
For 29 further keys of the list no source is known.

## NXP NTAG213/215/216

The NTAG memory layout, commands and lock/password configuration follow the
NXP data sheet "NTAG213/215/216 – NFC Forum Type 2 Tag compliant IC with
144/504/888 bytes user memory", Rev. 3.2. No content of the data sheet is
included.

The app and the screens of the LCDWIKI ES3C40P check the originality signature with our own ECDSA code on the
curve secp128r1 (SEC 2) and NXP's public key for NTAG21x from NXP AN11350,
as listed in [Proxmark3](https://github.com/RfidResearchGroup/proxmark3)
(`client/src/crypto/originality.c`, commit 4f771a39; GPL-3.0-or-later). The
tests in `tests/tst_tagidentity.cpp` use two signatures of genuine tags from
Proxmark3 `tools/recover_pk.py` (same commit). Only these numbers are used,
no code.

## NXP ICODE SLIX2

They check the originality signature of ICODE SLIX2 tags (NXP data sheet
SL2S2602 Rev. 4.2, 9.2.2: ECDSA on secp128r1) with the same code as for
NTAG. NXP does not publish the public key; OmniSpool uses the key Proxmark3
lists for "NXP ICODE DNA, ICODE 3, ICODE SLIX2"
(`client/src/crypto/originality.c`, commit 4f771a39; GPL-3.0-or-later). The
tests use three signatures from Proxmark3 `tools/recover_pk.py` (same
commit). Only these numbers are used, no code.
