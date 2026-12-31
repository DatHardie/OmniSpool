# Research: readers and microcontrollers

Collected 2026-12-03 for the design of the reader protocol and of future
reader and platform support. Facts come from the cited sources (data sheet
revision, repository file and line, release date from the GitHub API).
**Nothing here was tested on hardware** unless stated otherwise. Entries about
the extra controllers and the PC/USB devices come from a second research
pass and were not all re-checked. Update this file when a source changes or
a test confirms or refutes a statement.

Abbreviations: MFC = MIFARE Classic; Crypto1 = MFC authentication cipher;
Gen1a = magic MFC card unlocked with the 7-bit command 0x40 and 0x43
without CRC; NCI = NFC Controller Interface; CDC = USB serial (ACM);
DTR/RTS = serial control lines.

**What became of it (2026-12-26):** the firmware has its own drivers instead of the libraries
compared below, for the MFRC522, PN532, CLRC663, PN5180, PN7150, PN7160 and ST25R3916
([drivers](../../firmware/README.md#reader-drivers)). From the candidates, the Arduino boards, toolhead boards
with an RP2040 and the LCDWIKI ES3C40P with a touch display were added ([hardware](../hardware/README.md)). Boards with an
STM32, SAM3X8E, SAMD21, SAMD51 or nRF52840 wait for a license question ([roadmap](../../ROADMAP.md#more-hardware)).
The RC522, the PN532 and the CLRC663 were tried on hardware ([test status](../test-status.md)).

## Contents

- [Reader chips and modules](#reader-chips-and-modules)
- [PC and USB readers](#pc-and-usb-readers)
- [Arduino and C++ libraries](#arduino-and-c-libraries)
- [Microcontrollers](#microcontrollers)
- [Popular microcontrollers (survey 2026-12-12)](#popular-microcontrollers-survey-2026-12-12)
- [Popular readers (survey 2026-12-12)](#popular-readers-survey-2026-12-12)
- [Reader and board compatibility (2026-12-12)](#reader-and-board-compatibility-2026-12-12)
- [Serial link](#serial-link)
- [ArduinoJson on 8-bit microcontrollers](#arduinojson-on-8-bit-microcontrollers)
- [What this means for the reader protocol](#what-this-means-for-the-reader-protocol)
- [Open questions](#open-questions)
- [Sources](#sources)

## Reader chips and modules

Chips that our own firmware would drive on a microcontroller.

| Chip | RF | Crypto1 | Gen1a frames |
|---|---|---|---|
| MFRC522 | 14443-A only | in the chip | yes |
| WS1850S | 14443-A/B | as RC522 | unknown |
| PN532 | 14443-A/B, FeliCa, Jewel, NFCIP-1 | in the chip | yes |
| PN533 | as PN532 | in the chip | via libnfc |
| PN5180 | 14443-A/B, FeliCa, **15693** | in the chip | yes |
| CLRC663 | 14443-A/B, FeliCa, **15693** | in the chip | yes |
| MFRC630 | 14443-A only | in the chip | yes |
| PN7150 | 14443-A/B, **15693**, FeliCa | NCI command | not documented |
| PN7160, PN7161 | 14443-A/B, **15693**, FeliCa | NCI command | unknown |
| ST25R3916, 3916B | 14443-A/B, FeliCa, **15693** | **on the host** | yes |
| ST25R3911B | 14443-A/B, **15693**, FeliCa | on the host | yes |

- **Crypto1**: where the MFC login runs.
- **Gen1a frames**: the chip can send 7-bit frames and leave out the CRC, as a Gen1a card needs.

**MFRC522** (RC522)
- Interface: SPI 10 Mbit/s, I²C, UART.
- Crypto1: `MFAuthent` (§10.3.1.9).
- Gen1a frames: `TxLastBits` (§9.3.1.14) and `TxCRCEn` (§9.3.2.3). miguelbalboa sends 7-bit 0x40/0x43
  (`MFRC522.cpp:1726-1764`).
- Lifecycle: NXP page gone. DigiKey: MFRC52202HN1 obsolete (2026-12-12).

**WS1850S** (M5Stack Unit RFID2)
- Interface: I²C 0x28.
- Crypto1: M5Stack says "RC522 -> WS1850S, no functional differences".
- Gen1a frames: probably as RC522, but no WS1850S data sheet was checked.
- Lifecycle: not stated.

**PN532** (Elechouse V3/V4, Adafruit, Waveshare HAT, Seeed, DFRobot)
- Interface: I²C, SPI, HSU (UART).
- Crypto1: `InDataExchange` 0x60/0x61 (§7.3.8).
- Gen1a frames: `InCommunicateThru` adds the CRC (§7.3.9). `WriteRegister` on CIU_TxMode and CIU_BitFraming
  turns the CRC off and sends bit frames, as libnfc does (`pn53x.c:367,879`; `nfc-mfsetuid.c:222,369`).
- Lifecycle: Elechouse says NXP recommends the PN7160 instead of the PN532 for new designs. V4 is a drop-in
  for V3.

**PN533** (SCL3711)
- Interface: USB.
- Gen1a frames: via libnfc `pn53x`.
- Lifecycle: unknown.

**PN5180**
- RF: also 18000-3M3.
- Interface: SPI only, 7 Mbit/s.
- Crypto1: `MIFARE_AUTHENTICATE` 0x0C (Table 25).
- Gen1a frames: `SEND_DATA` takes the valid bits of the last byte (Table 15),
  `CRC_TX_CONFIG.TX_CRC_ENABLE` switches the CRC (Table 99).
- Lifecycle: NXP: Active (2026-12-12).

**CLRC663**
- RF: also ICODE EPC and 18000-3M3.
- Interface: SPI, I²C, UART.
- Crypto1: `MFAuthent` (§8.10.3.4).
- Gen1a frames: `TxLastBits` and `TxCRCEn` (§9.10.1).
- Data sheet: Rev 5.4, 2026-06.

**MFRC630**
- Interface: SPI, I²C, UART.
- Gen1a frames: as CLRC663.
- Data sheet: Rev 5.2, 2024-01.

**PN7150**
- Interface: I²C only, NCI 1.0 (UM10936 §3.2).
- Crypto1: NXP proprietary NCI TAG-CMD, `MFC_Authenticate_REQ` 0x40 (UM10936 §6.1.2-6.1.8).
- Gen1a frames: the NCI frame interface is byte-oriented. UM10936 Rev 2.0 documents no way to send 7 bits or
  to turn the CRC off.
- Lifecycle: WLCSP42 variant "Do not use for new designs. Planned for discontinuation" (DS Rev 4.2 §7).

**PN7160, PN7161**
- Interface: I²C or SPI, NCI 2.0.
- Crypto1: proprietary NCI, for MIFARE 1K/4K. Our driver sends the TAG-CMD of the PN7150
  (`OsrPn71xx.cpp`, `mfcAuth()`).
- Data sheet: Rev 4.2, 2026-07.

**ST25R3916, ST25R3916B** (X-NUCLEO-NFC06A1/08A1, M5Stack Unit NFC, Flipper Zero)
- Interface: SPI 10 Mbit/s, I²C up to 3.4 Mbit/s.
- Crypto1: the data sheet offers "low level modes" for MFC. M5Unit-NFC computes Crypto1 in software
  (`mifare_classic_crypto1.hpp`).
- Gen1a frames: "Transmit without CRC" (0xC5), `nbtx` = valid bits in the last byte.
- Data sheet: DS12484 Rev 8. Lifecycle unknown.

**ST25R3911B** (X-NUCLEO-NFC05A1)
- Interface: SPI 6 Mbit/s, 96-byte FIFO.
- Crypto1: via transparent/stream modes.
- Data sheet: DS11793 Rev 9, 2026-07. Lifecycle unknown.

## PC and USB readers

Devices the app could drive directly, without our firmware.

| Device | RF | MFC login | Gen1a frames |
|---|---|---|---|
| ACR122U | 14443-A/B, MIFARE, FeliCa, 18092 | `FF 82` / `FF 86` | via libnfc, **not tested** |
| ACR1252U | 14443-A/B, FeliCa | `FF 82` / `FF 86` | yes |
| ACR1552U | 14443-A/B, **15693**, FeliCa | `FF 82` / `FF 86` | 7 bits, CRC not noted |
| uTrust 3700 F | no 15693 | `FF 82` / `FF 86` | **no** |
| uTrust 3720 F | **15693** and 125 kHz | `FF 82` / `FF 86` | **no** |
| Proxmark3 Easy, RDV4 | LF and HF, see below | in software | yes |
| Chameleon Ultra | 14443-A and LF | in the chip | yes |
| Chameleon Lite | **no reader** | – | – |
| Flipper Zero | 14443-A/B, **15693**, FeliCa | in the firmware | only on the device |
| Android | NfcA/B/F/V | optional per device | no |
| iOS Core NFC | 14443, **15693**, 18092 | **no Crypto1** | no |

### PC/SC readers

The manuals of the three ACR readers are public.

**ACR122U** (contains a PN532, libnfc `acr122_usb.c:85-110`)
- RF: **no 15693**.
- Host protocol: PC/SC CCID.
- MFC login: API 2.04 §5.1-5.2.
- Raw frames: Direct Transmit `FF 00 00 00` with PN532 commands (§6.1). Gen1a is possible via libnfc pn53x,
  **not tested**.

**ACR1252U**
- RF: no 15693.
- Raw frames: `FF C2` Transparent Exchange can turn CRC and parity off and takes the valid bits.

**ACR1552U**
- Raw frames: `FF C2` with bit framing. Whether it can leave out the CRC is not noted.
- 15693: pass-through `FF FB`, the manual has a SLIX2 example. Custom commands A0-DF are marked "N/A".

**uTrust 3700 F, 3720 F**
- Raw frames: pass-through always adds the TX CRC, so **no Gen1a**.

### USB tools

**Proxmark3 Easy, RDV4** (RRG v4.23346, 2026-09-17, GPL-3.0)
- RF: LF and HF with 14a, 14b, 15, FeliCa, iCLASS, LEGIC and more (`cmdhf.c:713-755`).
- MFC login: software Crypto1 in the ARM firmware (`armsrc/mifareutil.c:205-235`).
- Raw frames: `hf 14a raw -b 7 40`, with a CRC only after `-c` (`cmdhf14a.c:1878-1895`).
- Host protocol: USB CDC "NG" frames (`doc/new_frame_format.md`, "for developers only"), normally driven by the
  pm3 client.
- Easy boards with 256 KB need `SKIP_*` builds.

**Chameleon Ultra** (v2.3.0, 2026-10-24, GPL-3.0)
- RF: the HF reader is 14443-A only, an RC522-family chip over SPI (`rc522.c`). LF: EM410x, HID Prox, ioProx
  and more.
- MFC login: `MFAuthent` of the reader chip (`rc522.c:1003-1019`).
- Raw frames: `HF14A_RAW` (2010) with bit length and an `append_crc` option (`app_cmd.c:708-760`). The firmware
  has its own Gen1a unlock (`rc522.c:920-935`).
- Host protocol: USB CDC-ACM and BLE Nordic UART Service. The wiki has the frame format (SOF 0x11, LRC, up to
  512 B).

**Chameleon Lite**
- No reader (wiki `hardware.md:49`).

**Flipper Zero** (ST25R3916, firmware 1.5.1)
- 15693: the stock app cannot write it.
- Raw frames: CLI `nfc raw` takes whole bytes only, so no 7-bit frames from the host. Gen1a works only in the
  NFC Magic app on the device.
- Host protocol: USB CDC CLI, meant for people. The protobuf RPC has **no NFC messages**.

### Phones

Both need a phone app.
- **Android**: MFC through `MifareClassic`. `NfcA.transceive` takes whole bytes and adds the CRC, so no Gen1a.
- **iOS Core NFC**: 15693 includes custom commands.

### Host software

Host stacks: pcsc-lite 2.5.4 (2026-11-18, BSD), pyscard 2.3.2 (2026-10-27,
LGPL-2.1).

libnfc (LGPL-3.0) has the drivers `acr122_pcsc`, `acr122_usb`, `acr122s`,
`arygon`, `pcsc` (generic), `pn532_i2c`/`spi`/`uart`, `pn53x_usb` and
`pn71xx`, but none for RC522, PN5180 or ST25R. Last release 1.8.0
(2020-05-22), last commit 2025-03-05: effectively unmaintained.

## Arduino and C++ libraries

| Library | Version | Released | License |
|---|---|---|---|
| miguelbalboa/rfid | 1.4.12 | 2025-02-17 | Unlicense |
| OSSLibraries/Arduino_MFRC522v2 | 2.0.6 | 2024-12-25 | LGPL-2.1 |
| libdriver/mfrc522 | v1.0.10 | 2026-10-25 | MIT |
| abobija/esp-idf-rc522 | 4.0.1 | 2026-09-15 | Apache-2.0 |
| m5stack/M5Unit-RFID | 0.2.1 | 2026-09-28 | MIT |
| adafruit/Adafruit-PN532 | 1.3.4 | 2025-02-18 | BSD |
| Seeed-Studio/PN532 | v1.1.0 | 2026-09-24 | BSD-3 |
| elechouse/PN532 | none | – | no license file |
| ATrappmann/PN5180-Library | none | – | LGPL-2.1 |
| tueddy/PN5180-Library | 2.3.7 | 2025-09-01 | LGPL-2.1 |
| ElectronicCats-PN7150 | v3.1.1 | 2025-12-04 | MIT |
| stm32duino/ST25R3916 | 2.1.0 | 2026-08-31 | ST SLA0052 |
| m5stack/M5Unit-NFC | 0.2.0 | 2026-12-01 | MIT |
| adafruit/Adafruit_MFRC630 | 1.1.3 | 2025-04-01 | MIT |

**RC522 and WS1850S**
- miguelbalboa/rfid: README "Feature status: complete freeze", maintained "sporadically".
- Arduino_MFRC522v2: SPI and I²C. Badge "maintained-very rarely", last commit 2026-01-04.
- libdriver/mfrc522: generic C, active.
- esp-idf-rc522: ESP-IDF only, active.
- M5Unit-RFID: WS1850S and MFRC522, active.

**PN532**
- Adafruit-PN532: `sendCommandCheckAck` is public, so raw commands are possible.
- Seeed-Studio/PN532: active (2026-10-11). The license is what GitHub detects.
- elechouse/PN532: library code last changed 2018-09-13.

**PN5180**
- ATrappmann/PN5180-Library: **archived**, last commit 2021.
- tueddy/PN5180-Library: 14443 and 15693, `mifareAuthenticate()` (`PN5180.cpp:519`).

**Other chips**
- ElectronicCats-PN7150: PN7150 and PN7160, active.
- stm32duino/ST25R3916: with NFC-RFAL 2.0.2, active. The license is proprietary.
- M5Unit-NFC: ST25R3916 with software Crypto1 and SLIX2, active.
- Adafruit_MFRC630: state not noted.

## Microcontrollers

### Memory and radio

| MCU / board | SRAM | Flash | Radio |
|---|---|---|---|
| ESP8266 (D1 mini) | about 50 kB | 4 MB | Wi-Fi |
| ESP32 | 520 KB | | Wi-Fi, BT 4.2, BLE |
| ESP32-S2 | 320 KB | | Wi-Fi only |
| ESP32-S3 | 512 KB | | Wi-Fi, BLE 5 |
| ESP32-C3 | 400 KB | | Wi-Fi, BLE 5 |
| ESP32-C6 | 512 KB | | Wi-Fi 6, BLE, 802.15.4 |
| ESP32-H2 | 320 KB | | BLE, 802.15.4, no Wi-Fi |
| Arduino Nano ESP32 | 512 KB | | Wi-Fi, BLE |
| Pico (RP2040) | 264 kB | 2 MB | – |
| Pico W (RP2040) | 264 kB | 2 MB | 802.11n, BT 5.2 |
| Pico 2 W (RP2350) | 520 kB | 4 MB | 802.11n, BT 5.2 |
| ATmega328P (Uno, Nano) | 2 KB | 32 KB | – |
| ATmega32U4 | 2.5 KB | 32 KB | – |
| Uno R4 Minima | 32 KB | 256 KB | – |
| Uno R4 WiFi | 32 KB | 256 KB | ESP32-S3 |
| STM32F103 | 20 KB | | – |
| STM32F401 | 64-96 KB | | – |
| STM32F411 | 128 KB | | – |
| nRF52840 (XIAO, Feather) | 256 KB | 1 MB | BLE 5.4, 802.15.4 |
| SAMD21 XIAO | 32 KB | 256 KB | – |
| Teensy 4.x | 1024 KB | | – |

An empty cell means: not noted.

- **ESP8266**: the 50 kB are heap and data in STA mode (DS v7.1 §3.1). The **ESP8266EX is NRND**
  (DS v7.1, 2025-11).
- **ESP32-S2**: the ESP32-S2FH2 is EOL.
- **Arduino Nano ESP32**: also has 8 MB PSRAM.
- **ATmega328P**: usable flash is 32256 B on the Uno and 30720 B on the Nano.
- **STM32F401**: the WeAct board is **discontinued**.

### Arduino cores

| Core | Latest | Released | Boards |
|---|---|---|---|
| esp8266/Arduino | 3.1.2 | **2023-03-20** | ESP8266 |
| arduino-esp32 | 4.0.0 | 2026-11-19 | all ESP32 above |
| arduino-pico | 6.5.0 | 2026-12-07 | RP2040, RP2350 |
| ArduinoCore-mbed | 4.6.0 | 2026-05-28 | RP2040 |
| ArduinoCore-avr | 1.8.8 | 2026-05-21 | ATmega328P, ATmega32U4 |
| ArduinoCore-renesas | 1.6.0 | 2026-06-03 | Uno R4 |
| stm32duino | 3.1.0 | 2026-11-12 | STM32 |
| Adafruit nRF52 | 1.7.0 | 2025-05-30 | nRF52840 |
| Seeed SAMD | v1.8.6 | 2026-05-21 | SAMD21 XIAO |
| Teensyduino | 1.62 | 2026-06-18 | Teensy 4.x |

esp8266/Arduino has commits until 2026-11.

### USB

**Espressif**
- **ESP8266 (D1 mini)**: bridge chip, Wemos links a CH340 driver. DTR/RTS drive GPIO0/EN.
- **ESP32**: bridge chip, DTR/RTS auto-reset.
- **ESP32-S2**: OTG.
- **ESP32-S3**: OTG and USB-Serial/JTAG.
- **ESP32-C3**: USB-Serial/JTAG (TRM v1.4 Table 30.3-2). RTS=1/DTR=0 resets, both set does nothing.
  The DevKitM-1 uses a bridge.
- **ESP32-C6, ESP32-H2**: USB-Serial/JTAG.
- **Arduino Nano ESP32**: native TinyUSB CDC, writes only with DTR.

**Raspberry Pi**
- **RP2040, RP2350**: native CDC. Opening the port does not reset the board, 1200 bit/s opens the boot loader.
  **It writes only with DTR** unless `ignoreFlowControl()` is set (arduino-pico `docs/serial.rst:70-79`).

**Arduino**
- **Uno (ATmega328P)**: ATmega16U2. DTR resets via 100 nF, so **every port open resets**. The boot loader then
  eats the first bytes for about 0.5 s.
- **Uno R4 Minima**: native USB.
- **Uno R4 WiFi**: the ESP32-S3 is the USB bridge and ignores DTR.
- **ATmega32U4**: native CDC, sends only with DTR.

**Others**
- **STM32F103, F401, F411**: native USB.
- **nRF52840**: native, DTR required.
- **SAMD21 XIAO**: native.
- **Teensy 4.x**: native 480 Mbit/s, no DTR check.

### Linux single-board computers

Linux single-board computers (e.g. Klipper printer hosts): the kernel has
`drivers/nfc/pn533` (PN532 over I²C/UART); libnfc has PN532 UART/I²C/SPI
drivers; nfcpy v1.0.4 (2022) supports the PN532 only over UART;
Adafruit_CircuitPython_PN532 2.4.9 (2026-04, MIT). RC522 Python libraries
are stale (2019-2023). No maintained PN5180 path was found.

## Popular microcontrollers (survey 2026-12-12)

Which microcontrollers are popular in the 3D-printing and maker scene
beyond those the app already lists (ESP8266, ESP32,
ESP32-S2/-S3/-C3/-C5/-C6/-H2/-P4/-S31, RP2040, RP2350,
ATmega328P/2560/32U4/4809, RA4M1). Three
sources, all read on 2026-12-12. Counts are computed as described, not
sales figures. Whether a chip meets OmniSpool's requirements is a separate
step.

### Filament tag projects

GitHub repository search (about 115 queries on keywords and topics such as
`openspool`, `spoolman`, `openprinttag`, `tigertag`); every hit with at
least 10 stars was checked by hand: 80 projects.
- 40 have no firmware (phone app, PC/SC, Proxmark3, server or
  specification) and 5 run on a Linux host (Raspberry Pi, Snapmaker U1).
- GitLab gave no hit with 3 or more stars; Codeberg refused the search
  (HTTP 429).
- Completeness is not guaranteed: the search matches name, description,
  topics and README only.

Projects with their own microcontroller firmware and at least 10 stars
(stars and evidence from the default branch):

| Project | GitHub stars | Microcontroller | Reader |
|---|---:|---|---|
| [OpenSpool](https://github.com/spuder/OpenSpool) | 797 | ESP32-S2, ESP32-S3 | PN532 |
| [SpoolEase](https://github.com/yanshay/SpoolEase) | 600 | ESP32-S3 | PN532 |
| [SpoolmanScale](https://github.com/Niko11111/SpoolmanScale) | 194 | ESP32-S3 | PN532 or PN7160 |
| [Filaman](https://github.com/ManuelW77/Filaman) | 179 | ESP32 | PN532 |
| [AMSPlusCore](https://github.com/Hades2001/AMSPlusCore) | 168 | ESP32-S3 | 2× RC522 |
| [ACE-RFID](https://github.com/DnG-Crafts/ACE-RFID) | 149 | ESP32, ESP8266, Pico W | RC522 |
| [K2-RFID (DnG-Crafts)](https://github.com/DnG-Crafts/K2-RFID) | 127 | ESP32, ESP8266, Pico W | RC522 |
| [FilaMan-System-ESP32](https://github.com/Fire-Devils/FilaMan-System-ESP32) | 48 | ESP32, ESP32-S3 | PN532 |
| [Tiger-Scale-V3](https://github.com/TigerTag-Project/Tiger-Scale-V3) | 38 | ESP32-S3 | 2× PN532 |
| [FreeMS](https://github.com/Aptimex/FreeMS) | 37 | ESP32 | 4× PN532 |
| [spoolsense_scanner](https://github.com/SpoolSense/spoolsense_scanner) | 31 | ESP32, ESP32-S3, -C3, -C5, -C6 | PN5180, PN532 or RC522 |
| [BoxRFID-Touch](https://github.com/TinkerBarn/BoxRFID-Touch) | 30 | ESP32 | PN532 |
| [snapmaker-u1-remote-rfid-reader](https://github.com/wasikuss/snapmaker-u1-remote-rfid-reader) | 25 | ESP32-C3 | PN532, RC522 |
| [espoolbuddy](https://github.com/CSchlipp/espoolbuddy) | 24 | ESP32-S3 | PN532 |
| [Filament-Scale-Database](https://github.com/TheoCominotto/Filament-Scale-Database) | 23 | ESP32 | RC522 |
| [Tiger-Scale](https://github.com/TigerTag-Project/Tiger-Scale) | 17 | ESP32 | 2× RC522 |
| [bambu-ams-rfid](https://github.com/Aleitao2/bambu-ams-rfid) | 17 | ESP32, ESP8266 | AMS reader board, PN532 |
| [Filament_HUB_Station](https://github.com/wlodeka/Filament_HUB_Station) | 16 | ESP32-S3 | PN532 |
| [K2-RFID (soylentOrange)](https://github.com/soylentOrange/K2-RFID) | 15 | ESP32-S2, ESP32-S3 | PN532 |
| [OpenTag-Station](https://github.com/76cb/OpenTag-Station) | 14 | ESP32-S3 | ST25R3916B |
| [spool-holder](https://github.com/jetforge/spool-holder) | 13 | ESP32 | MFRC522 |
| [TigerSpool-RFID](https://github.com/TigerTag-Project/TigerSpool-RFID) | 12 | ESP32-S3 | PN532 |
| [ams-nfc-sensor](https://github.com/KyoMio/ams-nfc-sensor) | 12 | ESP32 | 4× MFRC522 |
| [U1-Argus-Remote-RFID](https://github.com/TinkerBarn/U1-Argus-Remote-RFID) | 10 | ESP32-C3, ESP32-S3 | PN532 |
| [openprinttag_scanner](https://github.com/ryanch/openprinttag_scanner) | 10 | ESP32 | PN5180 |

- **Archived**: Filaman, Tiger-Scale.
- **ESPHome**: OpenSpool, FreeMS, espoolbuddy.
- **MicroPython**: snapmaker-u1-remote-rfid-reader, ams-nfc-sensor.
- **ESP-IDF**: AMSPlusCore. **Rust**: SpoolEase.

Evidence, as file and line:

**100 stars and more**
- OpenSpool: `firmware/lolin_s2_mini.yaml:2`, `firmware/lolin_s3_mini.yaml:2-3`
- SpoolEase: `core/.cargo/config.toml:19`, `shared/Cargo.toml:34`
- SpoolmanScale: `platformio.ini:10`, `README.md:100-101`
- Filaman: `platformio.ini:18,30`
- AMSPlusCore: `README.md:19-20`
- ACE-RFID: `Arduino/ESP32/README.md:13-14`, `Arduino/Pico_W/README.md:13-14`
- K2-RFID (DnG-Crafts): `Arduino/ESP32/README.md:13-14`, `Arduino/Pico_W/README.md:13-14`

**20 to 99 stars**
- FilaMan-System-ESP32: `platformio.ini:17,65`
- Tiger-Scale-V3: `platformio.ini:2,53`
- FreeMS: `README.md:15,30-31`
- spoolsense_scanner: `platformio.ini:42,45,58,96,134`
- BoxRFID-Touch: `README.md:3,242`
- snapmaker-u1-remote-rfid-reader: `src/rfid.py:4`
- espoolbuddy: `README.md:8,80-81`
- Filament-Scale-Database: `Code/ESP 32 Code/RFID.ino:6`

**10 to 19 stars**
- Tiger-Scale: `platformio.ini:2,6,19`
- bambu-ams-rfid: `README.md:10,25-26,37`
- Filament_HUB_Station: `platformio.ini:4,13`
- K2-RFID (soylentOrange): `platformio.ini:117,160`
- OpenTag-Station: `platformio.ini:9,21`
- spool-holder: `README.md:19,29`
- TigerSpool-RFID: `firmware/platformio.ini:10`
- ams-nfc-sensor: `README.md:12,28`
- U1-Argus-Remote-RFID: `README.md:31,60-61`
- openprinttag_scanner: `platformio.ini:13`

Per family (a project with several families counts in each, so stars
overlap): ESP32-S3 14 projects (1967 stars), ESP32 classic 8 (365), ESP32
variant not stated 5 (328), ESP32-C3 4 (66), ESP8266 3 (293), ESP32-S2 2
(812), RP2040 2 (276), ESP32-C6 2 (31), ESP32-C5 1 (31).

No project with at least 10 stars uses RP2350, an ATmega, RA4M1, nRF52,
SAMD or an STM32 maker board. Chips outside the app's list appear only
inside devices or vendor units:
- STM32WB55 in the Flipper Zero (13 Flipper apps, 9 of them below 10
  stars). The Flipper is a complete reader device with an ST25R3916
  (flipperzero-firmware `targets/f7/target.json:16`); see
  [PC and USB readers](#pc-and-usb-readers).
- GD32F303 / STM32F103 in the Anycubic ACE: replacement firmware
  (Jupsi/OpenCubic, 15 stars, binaries only) and firmware research
  (Simon-CR/ace2-pro-firmware-research, 14; tobecwb/ace2k, 9).
- STM32 in Prusa-Firmware-Buddy (1652 stars); the MCU of its
  OpenPrintTag reader module is not in the repository.
- CH32V006 in one project with 0 stars (mengxyz/PN0031).

Reader chips in the 26 projects with their own ESP, RP2040 or CH32V
firmware (including those below 10 stars): PN532 16, RC522 9, PN5180 2,
PN7160 1, ST25R3916B 1, AMS reader board 1, unknown 1.

### Printer boards

- Klipper `master` 9ef7a5b (2026-12-11): all 228 files in `config/`; the
  chip is the first one the header comment says to compile for. Toolboards
  are `sample-*` configs whose extruder sits on the board's own MCU.
- Marlin `bugfix-2.1.x` e7f30d6 (2026-12-11): 441 boards in
  `Marlin/src/core/boards.h`, chip from the board comment or from
  `Marlin/src/pins/pins.h`. Release 2.1.3 (2026-11-26) has 440.

| Chip | Klipper configs | Marlin boards |
|---|---:|---:|
| STM32F103 | 52 | 71 |
| ATmega2560 | 49 | 135 |
| ATmega1284P | 16 | 20 |
| STM32F407 | 14 | 36 |
| STM32F446 | 9 | 15 |
| STM32G0B1 | 9 | 7 |
| STM32F401 | 7 | 10 |
| SAM3X8E (Arduino Due) | 5 | 28 |
| LPC1768 | 5 | 15 |
| LPC1769 | 3 | 12 |
| STM32H723 | 2 | 13 |
| ATmega644P | 1 | 19 |
| AT90USB1286 | 1 | 7 |
| HC32F460 | 3 | 5 |
| GD32F103 | – | 4 |
| GD32F303 | – | 4 |
| STM32F072 | 2 | 3 |
| RP2040 | 1 | 3 |
| ESP32 (incl. S2, S3) | – | 16 |

- "–": Klipper has no Kconfig option for the chip.
- Of these chips, the app lists only the ATmega2560, the RP2040 and the ESP32.
- Toolboards among the Klipper configs: STM32G0B1 3, STM32F072 2, STM32F103 1.
- ATmega2560 in Marlin: 47 of the 135 boards are shared with the ATmega1280.
- LPC1768 and LPC1769 in Marlin: 2 more boards say "LPC1768/9".
- Per family, Klipper: STM32 104, AVR 69, ATSAM 12, LPC176x 9, others 3 or
  fewer.
- Per family, Marlin: AVR 169, STM32 169 (F1 72, F4 66, H7 16, G0 8,
  F0 5, F7 2), SAM3X 30, LPC176x 29, ESP32 16, others 8 or fewer.
- Klipper has no option for ESP chips, ATmega4809 or Renesas RA
  (`src/Kconfig:11-35`).
- Klipper supports CAN on stm32, SAME5x and rp2040 (`docs/CANBUS.md:7`).
  Its resonance guide uses a Pico or an ATmega328P Nano as accelerometer
  host (`docs/Measuring_Resonances.md:29-30,95-100,172`).

### Manufacturer figures and ecosystem

Published unit figures (primary sources only):

- **RP2040 + RP2350**: 8.4 million units sold in 2025, no split by chip (Raspberry Pi Holdings, FY2025
  results, p. 9).
- **Espressif, all chips**: 308.9 million chips sold in 2025, no split by chip (Espressif 2025 annual report,
  Chinese, p. 45).
- **STM32**: 20 billion units shipped since 2007 (ST, "STM32 family overview" PDF, 2026-11).
- **Nordic, all Cortex-M wireless SoCs**: more than 1 billion (Nordic news, 2020-09-30). For the nRF52 alone
  unknown.
- **Arduino Uno**: more than 10 million boards (Arduino blog, 2021-11-24).
- **Seeed XIAO, all variants**: more than 1.6 million boards (seeed.cc XIAO series page, undated).

No primary figure was found for AVR, SAMD, Teensy, CH32V or Renesas RA.

Downloads of Arduino core archives from GitHub releases (sum over all
releases; includes CI runs and reinstalls, so not a user count):
espressif/arduino-esp32 23.7 million, esp8266/Arduino 13.7 million,
earlephilhower/arduino-pico 1.66 million, stm32duino/Arduino_Core_STM32
0.94 million, SiliconLabsSoftware/arduino (EFR32MG24) 146 000,
dbuezas/lgt8fx (LGT8F328P) 95 000, openwch/arduino_core_ch32 2 000. The
cores of Arduino (AVR, SAMD, mbed, Renesas), Adafruit (nRF52, SAMD), Seeed
and Teensy are hosted outside GitHub releases: no figure.

The PlatformIO registry publishes no download counts, only
`popularity_rank` (49 platforms): 1 espressif32, 2 atmelavr, 3 native,
4 ststm32, 5 espressif8266, 6 teensy, 7 nordicnrf52, 8 raspberrypi,
9 atmelsam, 11 renesas-ra, 12 atmelmegaavr, 14 libretiny (Beken, Realtek),
21 lgt8f, 36 siliconlabsefm32, 40 nxpimxrt. CH32V is not in the registry.

### Candidates not in the app list

| Family | Klipper configs | Marlin boards | PlatformIO rank |
|---|---:|---:|---:|
| STM32 (F103, F401, F407, F446, G0B1, H723) | 104 | 169 | 4 |
| ATmega1284P | 16 | 20 | 2 |
| ATmega644P | 1 | 19 | 2 |
| ATmega1280 | 2 | 47 | 2 |
| SAM3X8E (Arduino Due) | 5 | 28 | 9 |
| LPC1768, LPC1769 | 9 | 29 | – |
| Teensy | – | 5 | 6 |
| nRF52 (nRF52840) | – | – | 7 |
| SAMD21, SAMD51 | 2 | 4 | 9 |
| GD32F103, GD32F303 | – | 8 | – |
| HC32F460 | 3 | 5 | – |
| AT32F403, AT32F407 | – | 3 | – |
| N32G452, N32G455 | – | 1 | – |
| AT90USB1286 | 1 | 7 | – |
| EFR32MG24 (Silicon Labs) | – | – | 36 |
| LGT8F328P | – | – | 21 |
| CH32V (WCH) | – | – | – |
| Beken, Realtek (LibreTiny) | – | – | 14 |

- **PlatformIO rank**: 2 (atmelavr) and 9 (atmelsam) stand for the whole family. CH32V is not in the registry.
- **Filament projects**: STM32 only inside devices (Flipper, ACE), GD32F303 inside the ACE, CH32V in 1 project
  with 0 stars. None for the others.
- **Units**: STM32 20 billion, Nordic over 1 billion (all SoCs).
- **Core downloads**: STM32 0.94 million, EFR32MG24 146 000, LGT8F328P 95 000, CH32V 2 000.
- **LPC1768, LPC1769**: Arduino core not checked.
- **SAMD21, SAMD51**: the 2 Klipper configs are for a SAME54 and a SAMC21 (toolboard).
- **LGT8F328P in Klipper**: a Kconfig option, but no config.
- The GD32, HC32, AT32 and N32 chips are printer-board chips.

The Flipper Zero (STM32WB55 with ST25R3916) is a complete device and
belongs to the reader research, not to this list.

Not verified: completeness of the project search; the MCU of the Prusa
OpenPrintTag module, the OpenAMS board and the QIDI Box; the split of the
Raspberry Pi and Espressif figures by chip; download counts outside GitHub
releases; the meaning of PlatformIO's `downloads_trend`. Nothing here was
built or tested.

### Requirements check (2026-12-12)

A candidate has to meet all four requirements (set by the maintainer):
1. a development board can be bought today, not only a printer mainboard;
2. an Arduino core installs with arduino-cli from a Board Manager index
   (its age is only reported);
3. the app can flash it: with esptool, through a UF2 boot loader installed
   at the factory, or with a maintained tool the app could ship as it
   ships esptool today (binaries for Windows, Linux and macOS, a license
   that allows redistribution);
4. hardware SPI and a serial link to the PC (USB CDC or a bridge chip).

5 V boards are allowed. Whether the full firmware fits only decides
between the full firmware and a Lite build. A first pass that allowed only
esptool and UF2 and required 3.3 V logic left only SAMD21, SAMD51 and
nRF52840. Board pages, `boards.txt` lines, licenses and boot loader sources
were read on 2026-12-12; nothing except the STM32 builds below was built,
and nothing was run on hardware.

#### Flashing tools

| Tool | Can the app ship it? | Release | Date |
|---|---|---|---|
| avrdude | yes | 8.3 | 2026-09-11 |
| bossac | only the Arduino fork | 1.9.1-arduino7 | 2026-11-26 |
| dfu-util | only the Arduino builds | 0.11-arduino6 | 2026-11-16 |
| wchisp | yes | 0.3.0 | 2024-10-03 |
| OpenOCD | yes, with one exception | 0.12.0 | 2023-01-14 |
| teensy_loader_cli | only if we build it | 2.3 | 2024-06-07 |
| stm32flash | partly | 0.7 | 2022-03-27 |
| adafruit-nrfutil | partly | 0.5.3.post17 | 2021 |

- **avrdude**: GPL-2.0-or-later. Official binaries for Linux x86_64/arm64/armv6, Windows x64/x86/arm64 and
  macOS x86_64 only. `urclock` since 7.1, 1200-baud touch (`-r`) since 7.3 (NEWS:838, :510).
- **bossac**: BSD-3. arduino/BOSSA has binaries for 9 hosts with SHA-256. Only this fork knows the nRF52
  (Nano 33 BLE). shumatech/BOSSA: last release 1.9.1 (2018), no Linux binaries.
- **dfu-util**: GPL-2.0-or-later. arduino/dfu-util has a static libusb and builds for 9 hosts. `-Q` (Uno R4
  Minima) exists only there. Upstream 0.11 (2021) has no Linux binaries. Windows needs the WinUSB driver.
- **wchisp**: GPL-2.0. A nightly build of 2026-11-15 exists. Binaries for Linux x64/aarch64, macOS x64/arm64
  and Windows x64, no armv7. Windows needs `CH375DLL64.dll` or WinUSB.
- **OpenOCD**: GPL-2.0-or-later. The exception is the EFR32MG24, it needs a build newer than the last release:
  - EFR32 Series 2 flash writing is on master since 2026-04-26 (c83c9688e0), not released.
  - The Arduino/Silicon Labs build `0.12.0-arduino1-static` has it (source unknown).
  - The Zephyr SDK OpenOCD has it from 1.0.0 on, per the Zephyr docs.
- **teensy_loader_cli**: GPL-3.0. No binaries; soft reboot (`-s`) only on Linux. Teensyduino's own upload tools
  are closed source without a license file.
- **stm32flash**: GPL-2.0-or-later. Binaries for x86_64 only.
- **adafruit-nrfutil**: the license file is BSD-3, but PyPI says proprietary. Binaries for Windows and macOS
  only, Python on Linux.

Other ways to flash:

- **ST-LINK mass storage**: yes, needs no tool. Copy the `.bin` to the drive of the on-board ST-LINK
  (UM1724 Rev 17 §7.4.3, UM2324 Rev 5 §6.4). UM2407 Rev 6 (Nucleo-H723ZG) lists mass storage in §1 but "only
  SWD and VCP" in §7.3.
- **STM32CubeProgrammer**: no or unclear. SLA0048 cl. 4 (ST devices only) and cl. 5 (no redistribution
  under open-source terms). Not needed for the boards below.
- **Simplicity Commander, Artery ISP Console, Ameba `upload_image_tool`**: no or unknown. The license text is
  not retrievable or missing. Ameba: the shipped binary has no identifiable source. Artery: Windows and Linux
  x86_64 only.

#### Result

**Boards meeting all four**

| Candidate | Boards | Flashed with |
|---|---|---|
| SAMD21 | Adafruit Feather M0 Express, QT Py M0, Seeed XIAO SAMD21 | UF2 |
| SAMD21 | Arduino MKR WiFi 1010, Nano 33 IoT | bossac |
| SAMD51 | Adafruit Feather M4 Express, ItsyBitsy M4, Metro M4 | UF2 |
| nRF52840 | Adafruit Feather nRF52840 Express, Seeed XIAO nRF52840 (Sense) | UF2 or serial DFU |
| STM32 | Nucleo F446RE, Nucleo G0B1RE | mass storage |
| SAM3X8E | Arduino Due | bossac, touch |
| EFR32MG24 | Seeed XIAO MG24 | OpenOCD |
| LGT8F328P | Electropeak board | avrdude |
| 8-bit Arduino | Uno R3, Nano, Mega 2560 | avrdude |
| 8-bit Arduino | Leonardo, Nano Every | avrdude, touch |
| Arduino Uno R4 | Minima | Arduino dfu-util |
| Arduino Uno R4 | WiFi | Arduino bossac |

Touch = the 1200-baud touch.

**Only with a manual step or extra hardware**

| Board | What it needs | Flashed with |
|---|---|---|
| Black Pill F401CC, F411CE | BOOT0 and reset before each flash | dfu-util |
| Blue Pill F103C8 | USB-serial adapter and BOOT0 jumper | stm32flash |
| Teensy 4.0, 4.1 | button press on Windows and macOS | teensy_loader_cli, built by us |
| Moteino MEGA (ATmega1284P) | external USB-serial adapter | avrdude |
| Adafruit QT Py CH32V203 | hold BOOT while plugging in | wchisp |

**Failed or unclear**, by the number of the requirement above

- **1, cannot be bought today**: Trinket M0 (SAMD21), ItsyBitsy nRF52840, Teensy 3.x, ATmega644P, ATmega1280 and
  AT90USB1286 (Teensy++ 2.0 discontinued). Nano 33 BLE (nRF52840): ABX00030 not available, Rev2 unknown.
- **1, availability unknown or not stated**: Arduino Zero (SAMD21), Arduino Nano Matter (EFR32MG24),
  CH32V003 and CH32X035 boards.
- **2 and 3**: LPC1768/1769, GD32F103/F303, HC32F460, N32G452/455 and Beken/Realtek (LibreTiny). They have no
  installable index or an entry without checksum. LibreTiny also fails 4 (no SPI library).
- **3**: SparkFun NORA-W306 (Realtek Ameba D) because of the Ameba tool; AT32F403A and F407 because of the
  Artery ISP Console. The F407 also fails 2; 1 is unknown for the AT32.
- **3, unclear**: Nucleo H723ZG (UM2407).

**Notes**

- **SAMD21**: UF2 family 0x68ed2b88. The 1200-baud touch keeps the UF2 boot loader active
  (adafruit/ArduinoCore-samd 1.7.17 `cores/arduino/Reset.cpp:80-93`). The Arduino boards need
  `--offset=0x2000` with bossac 1.9.
- **SAMD51**: UF2 family 0x55114460.
- **nRF52840**: the touch starts serial DFU, not the UF2 drive (Adafruit_nRF52_Bootloader 0.11.0
  `src/main.c:98`). UF2 needs a double reset, serial DFU needs adafruit-nrfutil.
- **STM32**: availability of the Nucleo and WeAct boards not checked; WeAct F401 discontinued
  (see [Microcontrollers](#microcontrollers)).
- **Teensy 4.0, 4.1**: in stock at SparkFun.
- **Arduino Due**: arduino:sam 1.6.12, archive dated 2019.
- **XIAO MG24**: flashed through its SAMD11 CMSIS-DAP. It needs an OpenOCD with Series 2 support.
- **Moteino MEGA**: runs 16 MHz at 3.3 V, outside the speed grade.
- **LGT8F328P**: the board has a CH340C. 2 KB RAM: Lite build.
- **CH32V203**: USB CDC only with the TinyUSB option. The WCH index has no wchisp tool package.
- **Arduino Uno R3, Nano, Mega 2560, Leonardo, Nano Every, Uno R4**: availability not checked. Uno and Nano
  need a Lite build (RAM).

Firmware 21 builds for STM32 with a test pin block (`ARDUINO_ARCH_STM32`,
SS `PIN_SPI_SS`, RST `PA1`; size only, not run), core 3.1.0, arduino-cli
1.5.1:

| Board (FQBN options) | Flash | Global RAM |
|---|---|---|
| BluePill F103C8 (`usb=CDCgen`) | 42784 of 65536 B | 4828 of 20480 B |
| BlackPill F401CC (`usb=CDCgen`) | 42964 of 262144 B | 5376 of 65536 B |
| BlackPill F411CE (`usb=CDCgen`) | 43172 of 524288 B | 5376 of 131072 B |
| Nucleo F446RE | 37372 of 524288 B | 2052 of 131072 B |
| Nucleo G0B1RE | 43032 of 262144 B | 2220 of 147456 B |
| Nucleo H723ZG | 50636 of 1048576 B | 2324 of 327680 B |

All six built without compiler warnings; arduino-cli only notes that the
MFRC522 library does not list the `stm32` architecture.

What the app would still need for the boards it does not support (2026-12-26):
- UF2: Board-ID and family entries next to RP2040/RP2350
  (`uf2FamilyFits()` and `isUf2()` in `src/core/firmwareflasher.cpp`), a `.uf2` image from
  the build (the SAMD cores produce `.bin` only) and a boot loader hint
  that does not mention BOOTSEL;
- wchisp and OpenOCD with Series 2 support, fetched like avrdude,
  arduino/BOSSA and Arduino dfu-util (`cmake/arduinotools.cmake`);
- a plain `.bin` copy for the ST-LINK drive;
- pin blocks in the sketch and in `OscHardware.cpp` of `OmniSpoolCore`.

Sources: the vendor product pages of the boards named; the cores'
`boards.txt` and `platform.txt` at the tags named (adafruit/ArduinoCore-samd
1.7.17, adafruit/Adafruit_nRF52_Arduino 1.7.0, Seeed-Studio cores 1.8.6
and 1.1.13, arduino:samd 1.8.14, arduino:mbed 4.6.0, arduino:renesas 1.6.0,
arduino:avr and megaavr 1.8.8, stm32duino 3.1.0, SiliconLabs 5.0.0,
openwch/arduino_core_ch32 1.0.7, dbuezas/lgt8fx v3.2.2, MCUdude MightyCore
and MegaCore 3.1.0, Ameba-AIoT/ameba-arduino-d V3.1.9, Teensyduino 1.62.0);
the tool repositories and releases named under [Flashing tools](#flashing-tools); ST AN2606
Rev 71, UM1724 Rev 17, UM2324 Rev 5, UM2407 Rev 6, SLA0048 Rev 6;
adafruit/uf2-samdx1, adafruit/Adafruit_nRF52_Bootloader 0.11.0,
adafruit/tinyuf2 0.36.0; microsoft/uf2 `utils/uf2families.json` at
70fdee51; libretiny-eu/libretiny `docs/status/supported.md:55`.

Not verified: availability where the vendor page states none or refused
the request (Arduino store, ST, WeAct, GigaDevice, Artery, NSING); the
Board-ID that units in shops report today; whether the cores actually
install with arduino-cli (only the index entries were read); the licenses
of Simplicity Commander, Artery ISP Console and the Teensyduino tools; the
source of the Arduino OpenOCD build; Windows drivers for the SAMD11
CMSIS-DAP and the DFU devices; the app's flashing of any of these boards.

## Popular readers (survey 2026-12-12)

Popular, affordable readers beyond those the app already lists (RC522,
PN532, PN5180, PN7150, ACR122U, Proxmark3 Easy, Chameleon Ultra).
Popularity comes from three sources: use in filament projects (see
[Filament tag projects](#filament-tag-projects)), support in widely used
software, and offers at vendors. Prices are exactly as shown on
2026-12-12; "marketplace" marks AliExpress and Amazon listings. No price
limit was set. Nothing was tested on hardware.

### Modules for the microcontroller

Software support:
- ESPHome 2026.11.3 (`esphome/components/`): `pn532` (`_i2c`, `_spi`),
  `pn7150` (`_i2c`) and `pn7160` (`_i2c`, `_spi`) on a shared `pn71xx`
  base with MIFARE Classic authentication through NCI (`pn71xx.h:37`),
  `rc522` (`_i2c`, `_spi`; UID only) and, since 2026.11.0, `st25r` /
  `st25r_spi` for the ST25R3916 and ST25R3916B (UID only, commit
  09b580e4ea). There is no core component for the PN5180, CLRC663 or
  WS1850S.
- Happy-Hare: `SUPPORTED_READER_TYPES = ('pn532', 'pn5180', 'pn7160',
  'rc522')` (`extras/mmu/unit/nfc/reader_factory.py:36`); its PN7160
  driver uses NCI MIFARE Classic authentication and ISO 15693 block reads
  (`pn7160_driver.py:93-116`).
- Arduino libraries (stars; PlatformIO `popularity_rank`, lower is more
  popular): m5stack/M5Unit-NFC (ST25R3916) 17, rank 192;
  m5stack/M5Unit-RFID (WS1850S) 7, rank 1095; stm32duino/ST25R3916 18,
  rank 1556; ElectronicCats-PN7150 (PN7150 and PN7160) 60, rank 3079;
  adafruit/Adafruit_MFRC630 10, rank 10959. For comparison:
  miguelbalboa/rfid 3055, rank 67; adafruit/Adafruit-PN532 494, rank 97.

| Chip / module | Filament projects | ESPHome | Cheapest offer found |
|---|---|---|---|
| PN7160 / PN7161 | 2 | yes | $21.80, Elechouse |
| ST25R3916 / ST25R3916B | 1 | UID only | $7.00, M5Stack |
| CLRC663 | 0 | external component only | 7,49 €, AliExpress |
| WS1850S (M5Stack RFID2) | 0 | not named | $4.95, M5Stack |
| FM17550 | see below | – | 12,29 €, AliExpress |
| ST25R3911B | 0 | – | $16.74, ST eStore |
| SI522 | 0 | – | no module found |
| PN7642 | 0 | – | $290, OM27642EVK only |
| MFRC630, JMY6xx | 0 | – | no module found |

Of these chips Happy-Hare supports only the PN7160 (I²C). The AliExpress prices are marketplace listings, the
M5Stack prices come from the shop JSON only.

What the chips can do with tags; the ST25R3916, CLRC663 and ST25R3911B are in
[Reader chips and modules](#reader-chips-and-modules):

| Chip | MFC | NTAG | 15693 | Gen1a |
|---|---|---|---|---|
| PN7160 / PN7161 | in the chip, NCI | yes | yes | unknown |
| WS1850S | in M5Stack's library | yes | no | unknown |
| FM17550 | in the chip | not named | no | bits present |
| SI522 | not listed | – | no | bits present |
| PN7642 | not named | yes | yes | unknown |

- **PN7160 / PN7161**: used by Happy-Hare and SpoolmanScale. The Elechouse offer is an I²C module, the NXP
  OM27160A1 costs $51.75, no module on marketplaces. NXP: Active.
- **ST25R3916 / ST25R3916B**: used by OpenTag-Station. The M5Stack offer is the NFC Unit U216. Elechouse
  ST25R3916B $13.90; AliExpress 13,59 € (marketplace). DigiKey: active; X-NUCLEO-NFC08A1 active (ST eStore).
- **CLRC663**: $12.80 at Elechouse. NXP: Active.
- **WS1850S**: ESPHome's `rc522_i2c` probably works. M5Stack's library has MFAuthent
  (`unit_MFRC522.cpp:719-723`). Gen1a: unknown (no data sheet). reichelt 4,99 € (not
  deliverable). Lifecycle not stated.
- **FM17550**: inside Snapmaker U1, QIDI Box and AMS boards (FM175xx). MFC: manual V1.0 §1.2. Gen1a: TxLastBits
  (§3.2.1.14) and TxCRCEn (§3.2.2.3) are present. Lifecycle unknown.
- **ST25R3911B**: the offer is the X-NUCLEO-NFC05A1, "not recommended for new designs".
- **SI522**: MFAuthent is not in the command table; TxLastBits and TxCRCEn are present. Lifecycle unknown.
- **PN7642**: NXP: Active.

Known chips for comparison: PN5180 AliExpress 4,59 € (marketplace),
Elechouse $12.80 (backorder); PN7150 Elechouse $28.90; RC522 reichelt
(Joy-IT) 6,55 €, AliExpress 0,47 € (marketplace); PN532 AliExpress
2,02 € (marketplace).

### USB readers for the PC

CCID driver list: LudovicRousseau/CCID `src/supported_readers.txt` at
18d713ddf5a0 (2026-11-26).

| Device | Filament projects | CCID list (line) | Cheapest offer found |
|---|---|---|---|
| ACR1552U | 4 | shouldwork (145) | 60,63 € excl. VAT, conrad |
| ACR1581U | 0 | shouldwork (143) | 66,00 €, Amazon.de |
| ACR1252U | 3 | shouldwork (139) | 52,00 €, Amazon.de |
| ACR1255U-J1 (USB and BLE) | 1 | shouldwork (140) | 58,82 € excl. VAT, conrad |
| HID OMNIKEY 5022 | nfc-agent | shouldwork (554) | 67,50 €, Amazon.de |
| Identiv/Hirsch uTrust 3700 F | nfc-agent | shouldwork (591) | 49,50 €, Amazon.de |
| Feitian R502 CL | 1 | shouldwork (432) | $45.00, Feitian store |
| ACR1281U-C1 | 0 | unsupported (1077) | 57,84 €, Amazon.de |
| SCL3711 (PN533) | 1 | not CCID | no offer found |
| ACR1251U | 0 | shouldwork (137) | no offer found |
| Flipper Zero | 15 apps | – | 179,00 €, Amazon.de |

The Amazon.de prices are marketplace listings.

What the readers can do with tags; the ACR1552U, ACR1252U and uTrust 3700 F are in
[PC and USB readers](#pc-and-usb-readers), the SCL3711 and the Flipper Zero below:

| Device | MFC | NTAG | 15693 | Gen1a |
|---|---|---|---|---|
| ACR1581U | yes | yes | yes | documented |
| ACR1255U-J1 | yes | Ultralight | no | documented |
| HID OMNIKEY 5022 | yes | yes | yes | unclear |
| Feitian R502 CL | in libnfc code | – | no | unknown |
| ACR1281U-C1 | yes | yes | no | not documented |

- **ACR1552U**: named by SimplyPrint/nfc-agent ("Recommended") and the READMEs of anycubic-nfc-filament,
  filament-db and OpenPrintTagGUI. Amazon.de 64,99 € (marketplace).
- **ACR1581U**: ISO 15693 with `FF FB`, Gen1a with `FF C2` (REF-ACR1581U V1.07 §5.3.5.4). ACS store USD 74.00
  net. Lifecycle: "NEW RELEASE".
- **ACR1255U-J1**: named by nfc-agent. Ultralight is documented. Gen1a documented: REF-ACR1255U-J1 V1.13
  §6.2.4.1. The newer model is the ACR1555U.
- **HID OMNIKEY 5022**: nfc-agent names the "OMNIKEY series". Gen1a unclear: PLT-03092 §8.1.7. Lifecycle: "General
  Availability".
- **Identiv/Hirsch uTrust 3700 F**: nfc-agent names the "uTrust series". Sold by Hirsch.
- **Feitian R502 CL**: the filament project has 8 stars. MFC support is known only from libnfc code.
- **SCL3711**: the filament project has 8 stars. Driver and tag functions: libnfc `pn53x_usb`. Lifecycle unknown.
- **ACR1251U**: end of life, says ACS.
- **Flipper Zero** (firmware 1.5.1):
  - It has a USB CDC command line. The offer is from the Flipper Devices store.
  - On the device: reads and writes MFC and NTAG, only reads ISO 15693.
  - From the PC: `nfc raw` with whole bytes (CRC optional) and `mfu wrbl`, no MFC write. The RPC has no NFC
    messages.
- No lifecycle statement: ACR1552U, ACR1252U, Feitian R502 CL, ACR1281U-C1, Flipper Zero.

ACR122U (already listed): ACS says it "has reached its end-of-life" and
names the ACR1552U as the newer model; the CCID list has it under
unsupported (line 1076); ACS warns of counterfeits (press release
2017-08-02). BerryBase sells it for 43,90 € incl. VAT; a clone on
Amazon.de costs 25,76 € (marketplace).

Not verified: prices behind JavaScript or refused requests (AliExpress
item pages, M5Stack product pages, Mikroe, flipper.net, Hirsch, HID);
ST's own lifecycle statements (st.com timed out); the WS1850S data sheet;
raw frames on the PN7160 (our driver uses UM11495 for the bus and the
sleep state); developer guides for the OMNIKEY 5422/5427 CK and the
Feitian R502.

Sources: esphome/esphome 2026.11.3; moggieuk/Happy-Hare; the library
repositories and the PlatformIO registry; NXP PN7160_PN7161 data sheet
Rev 4.2; Fudan FM17550 technical manual V1.0; SI522 data sheet Rev 1.10;
ACS REF-ACR1581U V1.07, REF-ACR1255U-J1 V1.13, API-ACR1281U-C1 V1.11;
HID OMNIKEY 5022 PLT-03092; LudovicRousseau/CCID;
flipperdevices/flipperzero-firmware 1.5.1; the shop pages named.

## Reader and board compatibility (2026-12-12)

Which reader module works with which board, and what the USB readers need
on each operating system. Derived from data sheets, module documents,
library files and board documents read on 2026-12-12. Nothing was built
or tested on hardware, except the build tests below. What was tried with the
OmniSpool firmware since: [test status](../test-status.md).

### Board classes

By the I/O voltage of the GPIOs:
- 3.3 V, 32-bit, not 5 V tolerant: ESP8266, ESP32 family, Pico/Pico W
  (RP2040), SAMD21 and SAMD51 boards, nRF52840 boards, Arduino Due, XIAO
  MG24, Teensy 4.x.
- 3.3 V, 32-bit, partly 5 V tolerant: Pico 2 (GPIO0–25, only while IOVDD
  is powered; RP2350 data sheet §14.9.1), STM32 boards (FT pins, but not
  PA5 on the Nucleo-F446RE/G0B1RE and not PA0–PA7 on the Blue Pill), QT Py
  CH32V203 (only PB6–PB8).
- 3.3 V, 8-bit: Moteino MEGA, Electropeak LGT8F328P (factory setting).
- 5 V, 8-bit: Uno R3, Nano, Mega 2560, Leonardo, Nano Every.
- 5 V, 32-bit: Uno R4 Minima and WiFi (Qwiic on the WiFi: 3.3 V).

Board limits that matter for readers:
- No free hardware UART, because the only one carries the host link:
  ESP8266, Uno R3, Nano, LGT8F328P. The ESP8266 also has no hardware I²C
  and one usable SPI (ESP8266EX data sheet v7.1 §4.3, §4.4, §4.6).
- No 5 V pin for a module: Moteino MEGA; Nano 33 IoT only with SJ1
  closed; the MKR WiFi 1010 data sheet contradicts itself.
- Small 3.3 V budget: Uno R3, Mega and Leonardo 50 mA (archived
  arduino.cc pages); Uno R4 Minima at most 100 mA including USB.
- A library's `architectures=` only ranks libraries and warns on a
  mismatch; it does not stop the build (arduino-cli
  `docs/library-specification.md:67-70`). Teensyduino, lgt8fx and the
  Moteino package all use the architecture name `avr`.

### Modules

| Module | Supply | Logic level | Interfaces | Signal pins |
|---|---|---|---|---|
| RC522 | 3.3 V | 3.3 V | SPI | 4–5 |
| PN532 | 3.3–5 V | I²C/HSU 5 V, SPI 3.3 V | I²C, SPI, HSU | I²C/HSU 2, SPI 4 |
| PN5180 | 5 V and 3.3 V | 3.3 V | SPI | 6 |
| PN7150 | 3–5 V and 1.8/3.3 V | max 3.6 V | I²C | 4 |
| PN7160 | 3.3 V and 3.3/5 V | 3.3 V | I²C or SPI | I²C 4, SPI 6 |
| ST25R3916B | 5 V, some also 3.3 V | 3.3 V | SPI or I²C | SPI 5, I²C 3 |
| ST25R3916 (U216) | 5 V | unknown | I²C 0x50 | 2 |
| CLRC663 | 5 V and "3V3" | as "3V3" | SPI, I²C, UART | SPI 4, I²C 2 |
| WS1850S (RFID2) | 5 V | 3.3 V | I²C 0x28 | 2 |
| FM17550 | 3.3 V | max 4.0 V | SPI | 5 |

**RC522** (blue module)
- MFRC522 VI max VDD(PVDD)+0.5 V (Rev 3.9 Table 150).
- I²C or UART only after cutting traces. RST is optional.

**PN532** (Elechouse V3/V4)
- I²C and HSU are shifted to 5 V. SPI runs at 3.3 V through 100 Ω.
- Elechouse calls 5 V on SPI fine; PN532 PVDD is max 4 V (Rev 3.6 Table 290).
- A switch or jumper selects the interface. IRQ and RSTO are optional.

**PN5180** (module, Future Electronics R1.1 schematic)
- It needs both 5 V (TVDD) and 3.3 V (PVDD, VBAT). No level shifter.
- NSS, BUSY and RST are required.

**PN7150** (Elechouse)
- VBAT 3–5 V and PVDD 1.8/3.3 V.
- VDD(PAD) is max 3.6 V; VEN may go up to VBAT.
- The pins include IRQ and VEN.

**PN7160** (Elechouse I²C and MINI, NXP OM27160)
- VDD 3.3 V and VANT 3.3/5 V; the MINI takes 3.3–5.5 V.
- "not 5 V logic signals" (Elechouse).
- The chip variant fixes I²C or SPI.

**ST25R3916B** (Elechouse module and Mini V2, X-NUCLEO-NFC08A1)
- The Elechouse module needs 5 V, the Mini V2 takes 3.3–5 V, the NFC08A1 5 V or 3.3 V.
- VDD_IO is 3.3 V on these boards; the chip allows up to 5.5 V (DS13541 Rev 11 Table 123).
- I2C_EN selects the interface; the NFC08A1 has SPI only. The libraries need IRQ.

**ST25R3916** (M5Stack NFC Unit U216)
- Supply through Grove. The schematic was not reachable. No IRQ.

**CLRC663** (Elechouse V1)
- 5 V feeds TVDD, the "3V3" pin feeds VDD and PVDD.
- The logic level is that of the "3V3" pin. Chip PVDD 3.0–5.5 V (Rev 5.4 Table 250); the vendor's documents
  disagree.
- A DIP switch selects the interface. PDOWN is one more pin.

**WS1850S** (M5Stack Unit RFID2)
- Supply through Grove; an HT7533 makes 3.3 V.
- I²C is pulled up to 3.3 V. The pad limit of the chip is unknown.

**FM17550** (AliExpress, board PN0010)
- Supply according to the silkscreen. Chip PVDD max 4.0 V (manual V1.0 Table 17-1).

### Libraries

`architectures=` from `library.properties` at the tag named:

**MFRC522**
- miguelbalboa/rfid 1.4.12: avr, megaavr, STM32F1, teensy, esp8266, esp32, samd, atmelsam, rp2040.
  SPI only. Used by the OmniSpool firmware up to version 22.
- OSSLibraries/Arduino_MFRC522v2 2.0.6: avr, megaavr, STM32F1, teensy, esp8266, esp32, samd.
  SPI and I²C. Clashes with miguelbalboa on the include path (issue #45).

**PN532**
- adafruit/Adafruit-PN532 1.3.4: `*`. Builds on all 30 test boards (nRF52840 up to the `.hex`). Open reports
  for I²C on the Pico (#113, #142) and SPI on the ESP32 (#117).
- Seeed-Studio/PN532 v1.1.0: `*`. Fails on STM32, Uno R4, the SAMD boards except the XIAO, and the MG24.

**PN5180**
- tueddy/PN5180-Library 2.3.7: `*`. Builds only for ESP32 ([build tests](#build-tests-2026-12-12)): it calls
  the four-argument `SPIClass::begin()` (`PN5180.cpp:87`), which only arduino-esp32 has. Has
  `mifareAuthenticate()` (`PN5180.cpp:519`).
- ATrappmann/PN5180-Library: `*`. Archived. Crashes on the ESP8266 (#23). 508 B buffer per instance.

**PN7150, PN7160**
- ElectronicCats-PN7150 v3.1.1: `*`. "NOT COMPATIBLE WITH ARDUINO AVR FAMILY" (`README.md:37`), yet it builds
  for AVR (build tests; not run). Fails on the Due. The IRQ pin is required.

**ST25R3916(B)**
- m5stack/M5Unit-NFC 0.2.0: esp32. Uses ESP-IDF GPIO interrupts.
- wilson-elechouse/ST25R3916, lewisxhe/ST25R3916-NFC-RFAL: esp32.
- stm32duino/ST25R3916 2.1.0 with NFC-RFAL 2.0.2: stm32. License ST SLA0052.

**CLRC663**
- tueddy/CLRC663-Library (no release): no `architectures=`. Builds only for ESP32 (build tests; AVR also
  issue #10).
- adafruit/Adafruit_MFRC630 1.1.3: `*`. Names only its MFRC630 breakout.

**WS1850S**
- m5stack/M5Unit-RFID 0.2.1: esp32. Drives the chip as an MFRC522 (`unit_WS1850S.hpp:21-23`).

**FM17550**
- DFRobot/DFRobot_FM17550 (no release): `*`. I²C only. Only the Uno is listed as tested.

### Matrix

direct = direct connection; shifter = level shifter on the lines from the board to the module. The columns are
the [board classes](#board-classes): 3.3 V, 8-bit means Moteino MEGA and LGT8F328P. The library notes refer to
the list above.

| Module | 3.3 V, 32-bit | 3.3 V, 8-bit | 5 V, 8-bit | 5 V, 32-bit |
|---|---|---|---|---|
| RC522 | direct | direct | shifter | shifter |
| PN532 (Elechouse) | direct | direct | direct | direct |
| PN5180 | direct | see below | shifter | shifter |
| PN7150 / PN7160 | direct | see below | shifter | shifter |
| ST25R3916(B) | direct | no library | no library | no library |
| CLRC663 | direct | direct | see below | see below |
| WS1850S (RFID2) | direct | direct | not checked | not checked |
| FM17550 | direct | direct | shifter | shifter |

**RC522**
- 3.3 V, 32-bit: the library lists esp8266, esp32, rp2040, samd, atmelsam (Due), STM32F1 and teensy, but not
  nrf52, silabs and ch32v. The firmware builds for stm32
  (see [Requirements check](#requirements-check-2026-12-12)).
- 3.3 V, 8-bit: the library lists avr.
- 5 V, 8-bit: shifter on 4–5 lines. The library lists avr and megaavr. Uno, Nano and Leonardo
  only with a Lite build.
- 5 V, 32-bit: the library does not list renesas_uno.

**PN532 (Elechouse)**
- 3.3 V, 32-bit: libraries for all architectures. No HSU on the ESP8266 (no free UART).
- 3.3 V, 8-bit: I²C or SPI (no free UART on the LGT8F328P).
- 5 V, 8-bit: over I²C or HSU (vendor). HSU not on Uno and Nano.
- 5 V, 32-bit: over I²C.

**PN5180**
- 3.3 V, 32-bit: needs a 5 V pin. The maintained library builds only for ESP32; other boards need our own
  driver.
- 3.3 V, 8-bit: the Moteino MEGA has no 5 V. No maintained library.
- 5 V, 8-bit: shifter on 6 lines, plus 3.3 V and 5 V. The 3.3 V budget is 50 mA on Uno, Mega and Leonardo. No
  maintained library.
- 5 V, 32-bit: 3.3 V at most 100 mA on the Minima.

**PN7150 / PN7160**
- 3.3 V, 32-bit: ElectronicCats names MKR, STM32H747, ESP32 and RP2040. It builds for all tested 32-bit boards
  except the Due. The ESP8266 has only software I²C.
- 8-bit, 3.3 V and 5 V: the README excludes AVR, but it builds (not run).
- 5 V, 32-bit: builds.

**ST25R3916(B)**
- Libraries only for ESP32 (M5Unit-NFC builds there) and STM32.

**CLRC663**
- 3.3 V, 32-bit: with the "3V3" pin at 3.3 V. tueddy builds only for ESP32, Adafruit_MFRC630 not for STM32 and
  the MG24.
- 3.3 V, 8-bit: Adafruit_MFRC630 builds.
- 5 V, 8-bit: the "3V3" pin at 5 V is within the data sheet (vendor documents disagree), otherwise a shifter.
  Adafruit_MFRC630 builds.
- 5 V, 32-bit: as 5 V, 8-bit, but Adafruit_MFRC630 fails.

**WS1850S (RFID2)**
- All boards over I²C. The M5 library is for ESP32 only.
- MFRC522v2's I²C driver builds on all 30 test boards (nRF52840 up to the `.hex`; not tested with the chip).
- 5 V boards: I²C is pulled up to 3.3 V; their input threshold was not checked.

**FM17550**
- 3.3 V, 32-bit: DFRobot (I²C) builds except on ESP8266, Pico, the Adafruit SAMD boards and nRF52840. The
  registers are MFRC522-compatible (miguelbalboa not tested).
- 5 V boards: shifter because PVDD is max 4.0 V.

### Build tests (2026-12-12)

Each test sketch creates the reader object, calls `begin()`, reads a UID
and, where the library can, authenticates a MIFARE Classic block. The
pins are fixed, so only the library is tested, not an example's pin
setup. Build only, nothing was run. arduino-cli 1.5.1; cores esp8266
3.1.2, esp32 4.0.0, rp2040 6.5.0, STM32 3.1.0, avr 1.8.8, megaavr 1.8.8,
renesas_uno 1.6.0.

Boards: ESP8266; ESP32, S3 and C3 ("ESP32"); Pico and Pico 2 ("Pico"); Nucleo F446RE and Black Pill F411
("STM32"); Uno, Mega, Leonardo and Nano Every; Uno R4 Minima.

| Library | Builds on |
|---|---|
| Adafruit PN532 1.3.4 | all boards |
| Seeed PN532 v1.1.0 | all except STM32 and Uno R4 |
| tueddy PN5180 2.3.7 | only ESP32 |
| ElectronicCats PN7150 3.1.1 (as PN7160) | all boards |
| Adafruit MFRC630 1.1.3 | all except STM32 and Uno R4 |
| tueddy CLRC663 415b5831 | only ESP32 |
| MFRC522v2 2.0.6 (I²C driver) | all boards |
| M5Unit-NFC 0.2.0 | only ESP32 |
| DFRobot FM17550 f54c4a60 | all except ESP8266 and Pico |

The README of the ElectronicCats library excludes AVR. First error where a build failed:

- **Seeed PN532**: no `setClockDivider` in the SPI class (`PN532_SPI.cpp:38`).
- **tueddy PN5180**: no four-argument `SPIClass::begin()` (`PN5180.cpp:87`).
- **Adafruit MFRC630**: no `setDataMode` in the SPI class (`Adafruit_MFRC630.cpp:336`).
- **tueddy CLRC663**: not found as a library (no `library.properties`, sources in `src/`). With the sources
  inside the sketch: no `TwoWire::begin(sda, scl)` (`CLRC663.cpp:87`) or `setPins` (`:94`).
- **M5Unit-NFC**: `esp_attr.h` missing (`unit_ST25R3916.hpp:14`). AVR: no `<cstdint>`. Uno R4: `abs` macro
  clash.
- **DFRobot FM17550**: `-Werror=return-type` at `DFRobot_FM17550.cpp:432`.

M5Unit-NFC needed `--jobs 4` and a 6 GB limit for the ESP32 builds; with
20 jobs under a 3 GB limit the build was killed. Global RAM of the test
sketches on the Uno: MFRC522v2 270 B, FM17550 355 B, MFRC630 408 B, Seeed
PN532 420 B, Adafruit PN532 482 B, PN7150 856 B.

The same sketches and the firmware 21 (with a test pin block, size
only) on the cores installed afterwards in a separate data directory:
arduino:samd 1.8.14, adafruit:samd 1.7.17, Seeeduino:samd 1.8.6,
adafruit:nrf52 1.7.0, Seeeduino:nrf52 1.1.13, arduino:sam 1.6.12,
SiliconLabs:silabs 5.0.0, teensy:avr 1.62.0, lgt8fx:avr 3.2.2,
MightyCore:avr 3.1.0 and WCH:ch32v 1.0.7, without post-install scripts.

Boards:
- Arduino SAMD: MKR WiFi 1010, Nano 33 IoT
- Adafruit SAMD: Feather M0 Express, QT Py M0, Feather M4, ItsyBitsy M4, Metro M4
- XIAO SAMD21
- nRF52840: Feather nRF52840, XIAO nRF52840
- Due, XIAO MG24, Teensy 4.0 and 4.1
- LGT8F328P, ATmega1284P (MightyCore), QT Py CH32V203

On the nRF52840 "builds" means compiled and linked to `.hex`. The last step calls `adafruit-nrfutil`
(`platform.txt:109,136`), which is not installed, so arduino-cli reports a failure.

| Sketch or library | Builds on |
|---|---|
| OmniSpool firmware 21 | all boards |
| Adafruit PN532 1.3.4 | all boards |
| Seeed PN532 v1.1.0 | all except Arduino SAMD, Adafruit SAMD and MG24 |
| tueddy PN5180 2.3.7 | none |
| ElectronicCats PN7150 3.1.1 (as PN7160) | all except the Due |
| Adafruit MFRC630 1.1.3 | all except the MG24 |
| tueddy CLRC663 415b5831 | none |
| MFRC522v2 2.0.6 (I²C driver) | all boards |
| M5Unit-NFC 0.2.0 | none |
| DFRobot FM17550 f54c4a60 | all except Adafruit SAMD and nRF52840 |

First error:

- **Seeed PN532**: no `setClockDivider` (`PN532_SPI.cpp:36`/`:38`). Adafruit SAMD: `SerialUSB` not declared
  (`PN532_debug.h:11`).
- **tueddy PN5180**: no four-argument `SPIClass::begin()` (`PN5180.cpp:87`).
- **ElectronicCats PN7150**: on the Due `Sleep(int)` is ambiguous (`P2P_NDEF.cpp:239`).
- **Adafruit MFRC630**: on the MG24 "unknown type name 'using'" in the core's `Arduino.h:32`.
- **tueddy CLRC663**: not found as a library.
- **M5Unit-NFC**: `esp_attr.h` missing. AVR: no C++ standard library.
- **DFRobot FM17550**: `-Werror=return-type` at `DFRobot_FM17550.cpp:432`.

Firmware 21 sizes there (flash / global RAM as the core reports them):
LGT8F328P 26644 of 29696 B / 1923 of 2048 B (as tight as the Uno);
ATmega1284P 26434 of 130560 B / 1920 of 16384 B; QT Py CH32V203
30632 of 229376 B / 1748 of 10240 B; MKR WiFi 1010 32296 B / 3668 B;
Nano 33 IoT 31464 B / 4240 B; Adafruit SAMD boards 35420–36480 B flash
(RAM not reported); XIAO SAMD21 56836 B flash; Due 31884 of 524288 B;
Teensy 4.0 34224 B code, 8128 B variables in RAM1 (`teensy_size`); XIAO
MG24 946064 of 1572864 B / 137604 of 262144 B (the core links its radio
stack).

### USB readers by operating system

| Device | Windows | Linux | macOS |
|---|---|---|---|
| PC/SC readers | inbox CCID driver | pcsc-lite with libccid | Apple's class driver |
| Flipper Zero, Proxmark3, Chameleon Ultra | usbser (CDC ACM) | `cdc_acm` | built in |

**PC/SC readers**
- ACR1552U, ACR1581U, ACR1252U, ACR1255U-J1, ACR122U, OMNIKEY 5022, uTrust 3700 F and Feitian R502 CL. All are
  USB class 0x0B.
- Windows: the class driver is for x64; ARM64 unknown. Linux: x86_64, aarch64 and armv7. macOS: x86_64 and
  arm64.
- ACR1552U and ACR1581U: Linux needs libccid 1.5.3 or newer (Debian 12 and Ubuntu 22.04 are older). On macOS
  only Apple's driver (not in IFD CCID 1.5.1).

**ACR122U and SCL3711**
- Linux: the kernel's `pn533_usb` claims them (`drivers/nfc/pn533/usb.c`). Blacklist `nfc`, `pn533` and
  `pn533_usb`.
- The SCL3711 is not CCID: libnfc `pn53x_usb` or the vendor driver.

**Escape commands** (`SCardControl`)
- Windows: registry value `EscapeCommandEnable`.
- Linux: `ifdDriverOptions` 0x0001 (root, CCID `src/Info.plist.src:53-59`).
- macOS: unknown with Apple's driver.
- Pseudo-APDUs over `SCardTransmit` (`FF 82`, `FF 86`, `FF C2`, `FF FB`) do not need escape.

**Flipper Zero, Proxmark3, Chameleon Ultra**
- Linux: `dialout` or udev; the Proxmark3 also needs a ModemManager rule.
- Proxmark3 releases have no binaries.
- The Chameleon Ultra command line exists only for Windows x64, Linux x86_64 and macOS arm64.

Not verified: the WS1850S data sheet; the M5Stack U216 schematic; whether
sold PN5180 modules match the R1.1 schematic; whether the ST25R3916 I/O
limit of 5.5 V holds with VDD_IO at 3.3 V; any library or firmware on
hardware other than the RC522 on the NodeMCU (since then:
[test status](../test-status.md)); the nRF52840 builds after
the `.hex` step; Windows on ARM64 drivers; escape commands through
Apple's driver.

Sources: NXP MFRC522 Rev 3.9, PN532/C1 Rev 3.6, PN5180 Rev 4.3, PN7150
Rev 4.2, PN7160_PN7161 Rev 4.2, CLRC663 Rev 5.4; ST DS12484 Rev 8,
DS13541 Rev 11, UM3007 Rev 3; Fudan FM17550 manual V1.0; Elechouse, M5Stack,
Adafruit and Joy-IT module documents; the library repositories at the tags
named; ESP8266EX v7.1, RP2040 and RP2350 data sheets, the board documents
and the cores' variant files; LudovicRousseau/CCID at 18d713dd; Microsoft
dn653571; apple-oss-distributions/SmartcardCCID-55036; Linux
`drivers/nfc/pn533/usb.c`; nfc-tools/libnfc; flipperzero-firmware 1.5.1,
RfidResearchGroup/proxmark3 v4.23346, RfidResearchGroup/ChameleonUltra
v2.3.0.

### CLRC663: measured settings (2026-12)

Measured on a CLRC66301/02 at 3.3 V: with TxAmp, DrvCon and RxThreshold of Tables 278 and 288 noise broke every MIFARE Classic login; carrier 1000 mV below TVDD, CwMax off and MinLevel C: 400 of 400 logins, 187 of 188 answers to a write (MinLevel 8: 389 and 42 of 47; a tag disturbs the receiver while it saves). ISO 15693, measured with an ICODE SLIX2: transmitter of Table 288, gain 51 dB, MinLevel C; collision detection off, because it reported collisions for a single tag. Wi-Fi traffic of the ES3C40P disturbs the carrier of Table 288: reading 32 blocks worked in 1 of 70 tries; with the carrier 1000 mV below TVDD and CwMax off in 65 of 70, without traffic 69 of 80 both ways. On the ES3C40P, with 3.3 V and GND from another board, the field garbles SPI: of 174000 register accesses 59 at 4 MHz, 0 at 6.7 MHz, 1 at 8 MHz, 357 at 10 MHz; with Table 278 1686, 8, 8 and 5914; none with the field off. The values above were measured at 4 MHz.

## Serial link

- ESP8266 core 3.1.2 has a 256-byte UART receive buffer by default
  (`cores/esp8266/HardwareSerial.cpp:41`, `_rx_size(256)`); our firmware
  enlarges it to one line (`LINE_BUF` in `firmware/OmniSpool/OmniSpool.ino`).
- arduino-esp32 4.0.0 drops USB-Serial/JTAG input when its receive queue
  (256 bytes by default) is full (`cores/esp32/HWCDC.cpp:381`, `:652`); our
  firmware sizes it for one line, too.
- Our firmware drops a line of more than 300 characters (`MAX_LINE`) and
  answers `line_too_long`; only during `fwupdate` lines may be longer.
- Opening the port of the D1 mini under Linux does not reset it: no
  `ready` arrives, so the app pings after connecting (measured twice,
  see [firmware/PROTOCOL.md](../../firmware/PROTOCOL.md)).
- Several native-USB cores send nothing until the host asserts DTR:
  arduino-pico, TinyUSB (Nano ESP32), ATmega32U4, nRF52, Uno R4 Minima
  (`SerialUSB.cpp:27`, 1.6.0), Due Native port (`USB/CDC.cpp:273`, 1.6.12).
- RTS=1 with DTR=0 resets ESP chips with USB-Serial/JTAG (checked only in
  the ESP32-C3 TRM; C6/H2 and probably S3 use the same block).
- The Uno resets on every port open; the boot loader needs about 0.5 s.

## ArduinoJson on 8-bit microcontrollers

- Current version: v7.4.3 (2026-03-02, MIT).
- The author recommends staying on v6 for 8-bit chips: "If your program
  targets 8-bit microcontrollers, I recommend keeping version 6"
  (arduinojson.org/v7/how-to/upgrade-from-v6/). The 7.2 release notes say
  the same. In v6 a slot is 6 B (8 B with long long).
- v7 always allocates on the heap.
- Hard limits on AVR (`Configuration.hpp` at v7.4.3):
  - at most 255 slots (`SLOT_ID_SIZE=1`, lines 98-101);
  - pools of 16 slots, 96 B each (lines 112-114);
  - strings of at most 255 characters (lines 140-142);
  - no double and no long long (lines 72-86);
  - nesting limit 10.
- `deserializeJson(Serial)` reads straight from the stream and needs no
  line buffer (reduce-memory-usage guide, tip 1).
- There is no official figure for the largest practical document in 2 KB
  RAM; it has to be measured.

## What this means for the reader protocol

Conclusions drawn from the sections above, not tested:

- Where Crypto1 runs differs by device: in the reader chip (RC522, PN532,
  PN5180, CLRC663), on the host or microcontroller (ST25R, Proxmark3,
  Flipper Zero) or not at all (iOS). The protocol should therefore send
  keys from the app and leave the authentication method to the firmware.
- Gen1a (7-bit frames, CRC off) is not available or not documented on
  PN7150/PN7160, uTrust readers, Flipper Zero from the host, Android and
  iOS. Functions that probe or write Gen1a cards (the magic card probes of
  `select` and the UFUID clone, protocol 4) cannot work there; a front end
  announces short frames and frames without CRC in `readers[].raw`
  ([PROTOCOL.md](../../firmware/PROTOCOL.md)).
- ISO 15693 (OpenPrintTag, MakerBot) needs a PN5180, CLRC663, ST25R39xx,
  PN7150/PN7160, ACR1552U or Proxmark3. The RC522 and PN532 cannot do it.
- PC/SC readers, Proxmark3 and Chameleon Ultra have their own host
  protocols. They fit best as app-side reader backends next to our serial
  protocol, not as firmware targets.
- The app should assert DTR and avoid the RTS=1/DTR=0 state when it opens
  a port, and wait about 1 s after opening an Uno.
- An ATmega328P build stays small: short lines, no Bambu functions.

See [tag-formats.md](tag-formats.md#what-a-reader-must-be-able-to-do) for
the reader operations each tag format needs.

## Open questions

- WS1850S raw framing (7-bit frames, CRC off).
- PN7150/PN7160: 7-bit frames and CRC off through NCI.
- Lifecycle status of ST25R39xx and PN533 from the vendor (st.com timed
  out; DigiKey lists the ST25R3916, ST25R3916B and ST25R3911B as active).
- Largest JSON document ArduinoJson can handle on an ATmega328P.
- Whether ESP32-S3, C6 and H2 behave like the C3 for RTS=1/DTR=0.

## Sources

- NXP data sheets: MFRC522 Rev 3.9, PN5180 Rev 4.3, PN7150 Rev 4.2,
  PN7160 Rev 4.2, CLRC663 Rev 5.4, MFRC630 Rev 5.2; user manuals UM0701-02
  (PN532) and UM10936 Rev 2.0 (PN7150), all at https://www.nxp.com/docs/en/
- ST data sheets DS12484 Rev 8 (ST25R3916) and DS11793 Rev 9 (ST25R3911B)
- ACS: API-ACR122U-2.04; ACR1252U and ACR1552U reference manuals
- Identiv/Hirsch uTrust 3700 F and 3720 F manuals
- Espressif data sheets for ESP8266 (v7.1), ESP32, ESP32-C3, S2, S3, C6,
  H2 and the ESP32-C3 TRM v1.4 (https://documentation.espressif.com)
- https://developer.android.com (android.nfc.tech) and
  https://developer.apple.com (Core NFC)
- Wemos D1 mini product page; https://docs.m5stack.com/en/unit/rfid2;
  Elechouse PN532 V4 page; Raspberry Pi Pico-series documentation
- Arduino `docs-content`
  `retired/01.boards/arduino-uno-rev3-with-long-pins/content.md:119-125`
- GitHub repositories as named above (release dates via the GitHub
  API): https://github.com/RfidResearchGroup/proxmark3,
  https://github.com/RfidResearchGroup/ChameleonUltra,
  https://github.com/nfc-tools/libnfc, https://github.com/miguelbalboa/rfid,
  https://github.com/bblanchon/ArduinoJson,
  https://github.com/earlephilhower/arduino-pico,
  https://github.com/esp8266/Arduino, https://github.com/espressif/arduino-esp32
- https://arduinojson.org/v7/how-to/upgrade-from-v6/ and
  https://arduinojson.org/v7/how-to/reduce-memory-usage/
- Survey 2026-12-12: GitHub REST API (`search/repositories`, `repos`,
  `git/trees`, `releases`) and the files of the projects named above;
  https://github.com/Klipper3d/klipper at 9ef7a5b018ce;
  https://github.com/MarlinFirmware/Marlin at e7f30d6958f0 and tag 2.1.3;
  https://github.com/flipperdevices/flipperzero-firmware;
  https://api.registry.platformio.org/v3/packages/platformio/platform/ststm32
  (and the other platforms);
  https://investors.raspberrypi.com/reports/11/document (FY2025 final results);
  https://www.espressif.com (2025 annual report);
  ST "microcontrollers-stm32-family-overview.pdf" (https://www.st.com);
  https://www.nordicsemi.com/Nordic-news (2020-09-30);
  https://blog.arduino.cc/2021/11/24/; https://www.seeed.cc (XIAO series)
