# Research: readers and microcontrollers

Collected 2026-12-03 for the design of the reader protocol and of future
reader and platform support. Facts come from the cited sources (data sheet
revision, repository file and line, release date from the GitHub API).
**Nothing here was tested on hardware** unless stated otherwise. Rows about
the extra controllers and the PC/USB devices come from a second research
pass and were not all re-checked. Update this file when a source changes or
a test confirms or refutes a statement.

Abbreviations: MFC = MIFARE Classic; Crypto1 = MFC authentication cipher;
Gen1a = magic MFC card unlocked with the 7-bit command 0x40 and 0x43
without CRC; NCI = NFC Controller Interface; CDC = USB serial (ACM);
DTR/RTS = serial control lines.

## Contents

- [Reader chips and modules](#reader-chips-and-modules)
- [PC and USB readers](#pc-and-usb-readers)
- [Arduino and C++ libraries](#arduino-and-c-libraries)
- [Microcontrollers](#microcontrollers)
- [Serial link](#serial-link)
- [ArduinoJson on 8-bit microcontrollers](#arduinojson-on-8-bit-microcontrollers)
- [What this means for the reader protocol](#what-this-means-for-the-reader-protocol)
- [Open questions](#open-questions)
- [Sources](#sources)

## Reader chips and modules

Chips that our own firmware would drive on a microcontroller.

| Chip / module | RF | MFC Crypto1 | 7-bit frames / CRC off / custom commands | Host interface | Lifecycle |
|---|---|---|---|---|---|
| MFRC522 (RC522) | 14443-A only | in the chip (`MFAuthent`, §10.3.1.9) | yes: `TxLastBits` (§9.3.1.14), `TxCRCEn` (§9.3.2.3); miguelbalboa `MFRC522.cpp:1726-1764` sends 7-bit 0x40/0x43 | SPI 10 Mbit/s, I²C, UART | unknown |
| WS1850S (M5Stack Unit RFID2) | 14443-A/B | M5Stack: "RC522 -> WS1850S, no functional differences" | probably as RC522; no WS1850S data sheet checked, so **unknown** | I²C 0x28 | not stated |
| PN532 (Elechouse V3/V4, Adafruit, Waveshare HAT, Seeed, DFRobot) | 14443-A/B, FeliCa, Jewel, NFCIP-1 | in the chip (`InDataExchange` 0x60/0x61, §7.3.8) | `InCommunicateThru` adds CRC (§7.3.9); CRC off and bit frames via `WriteRegister` CIU_TxMode/CIU_BitFraming, as libnfc does (`pn53x.c:367,879`; `nfc-mfsetuid.c:222,369`) | I²C, SPI, HSU (UART) | Elechouse: NXP recommends PN7160 instead of PN532 for new designs; V4 is a drop-in for V3 |
| PN533 (SCL3711) | as PN532 | in the chip | via libnfc `pn53x` | USB | unknown |
| PN5180 | 14443-A/B, MFC, FeliCa, **15693**, 18000-3M3 | in the chip (`MIFARE_AUTHENTICATE` 0x0C, Table 25) | `SEND_DATA` takes the valid bits of the last byte (Table 15); `CRC_TX_CONFIG.TX_CRC_ENABLE` (Table 98) | SPI only, 7 Mbit/s | unknown |
| CLRC663 | 14443-A/B, MFC, FeliCa, **15693**, ICODE EPC, 18000-3M3 | in the chip (`MFAuthent`, §8.10.3.4) | `TxLastBits`, `TxCRCEn` (§9.10.1) | SPI, I²C, UART | DS Rev 5.4, 2026-06 |
| MFRC630 | 14443-A and MFC only | in the chip | as CLRC663 | SPI, I²C, UART | DS Rev 5.2, 2024-01 |
| PN7150 | 14443-A/B, **15693**, FeliCa, MFC | NXP proprietary NCI TAG-CMD, `MFC_Authenticate_REQ` 0x40 (UM10936 §6.1.2-6.1.6) | NCI frame interface is byte-oriented; UM10936 Rev 2.0 documents no 7-bit or CRC-off path, so Gen1a **not documented** | I²C only, NCI 1.0 (UM10936 §3.2) | WLCSP42 variant "Do not use for new designs. Planned for discontinuation" (DS Rev 4.2 §7) |
| PN7160 / PN7161 | 14443-A/B, **15693**, FeliCa, MIFARE 1K/4K | proprietary NCI (not checked) | **unknown** | I²C or SPI, NCI 2.0 | DS Rev 4.2, 2026-07 |
| ST25R3916 / 3916B (X-NUCLEO-NFC06A1/08A1, M5Stack Unit NFC, Flipper Zero) | 14443-A/B, FeliCa, **15693** | **on the host**: data sheet offers "low level modes" for MFC; M5Unit-NFC has software `mifare_classic_crypto1.hpp` | "Transmit without CRC" (0xC5); `nbtx` = valid bits in last byte | SPI 10 Mbit/s, I²C up to 3.4 Mbit/s | DS12484 Rev 8; status unknown |
| ST25R3911B (X-NUCLEO-NFC05A1) | 14443-A/B, **15693**, FeliCa | on the host, via transparent/stream modes | yes | SPI 6 Mbit/s, 96-byte FIFO | DS11793 Rev 9, 2026-07; status unknown |

## PC and USB readers

Devices the app could drive directly, without our firmware.

| Device | RF | MFC auth | Raw frames / Gen1a | Host protocol |
|---|---|---|---|---|
| ACR122U (contains a PN532, libnfc `acr122_usb.c:85-110`) | 14443-A/B, MIFARE, FeliCa, 18092; **no 15693** | `FF 82` / `FF 86` (API 2.04 §5.1-5.2) | Direct Transmit `FF 00 00 00` with PN532 commands (§6.1); Gen1a possible via libnfc pn53x, **not tested** | PC/SC CCID, manual public |
| ACR1252U | 14443-A/B, FeliCa; no 15693 | `FF 82` / `FF 86` | `FF C2` Transparent Exchange: CRC and parity off, valid bits | PC/SC, manual public |
| ACR1552U | 14443-A/B, **15693**, FeliCa | `FF 82` / `FF 86` | `FF C2` with bit framing; 15693 pass-through `FF FB` (manual has a SLIX2 example); custom commands A0-DF marked "N/A" | PC/SC, manual public |
| uTrust 3700 F / 3720 F | 3700: no 15693; 3720: 15693 and 125 kHz | `FF 82` / `FF 86` | pass-through always adds TX CRC, so **no Gen1a** | PC/SC |
| Proxmark3 Easy / RDV4 | LF and HF: 14a, 14b, 15, FeliCa, iCLASS, LEGIC and more (`cmdhf.c:713-755`) | software Crypto1 in the ARM firmware (`armsrc/mifareutil.c:205-235`) | `hf 14a raw -b 7 40`; CRC only with `-c` (`cmdhf14a.c:1878-1895`) | USB CDC "NG" frames (`doc/new_frame_format.md`, "for developers only"), normally driven by the pm3 client; 256 KB Easy boards need `SKIP_*` builds; RRG v4.23346 (2026-09-17), GPL-3.0 |
| Chameleon Ultra | HF reader 14443-A only (RC522-family chip over SPI, `rc522.c`); LF EM410x, HID Prox, ioProx and more | the reader chip's `MFAuthent` (`rc522.c:1003-1019`) | `HF14A_RAW` (2010): bit length and `append_crc` option (`app_cmd.c:708-760`); firmware has its own Gen1a unlock (`rc522.c:920-935`) | USB CDC-ACM and BLE Nordic UART Service; frame format in the wiki (SOF 0x11, LRC, up to 512 B); v2.3.0 (2026-10-24), GPL-3.0 |
| Chameleon Lite | **no reader** (wiki `hardware.md:49`) | – | – | – |
| Flipper Zero (ST25R3916) | 14443-A/B, 15693, FeliCa | firmware Crypto1 | CLI `nfc raw` takes whole bytes only, so no 7-bit frames from the host; Gen1a only in the on-device NFC Magic app; stock app cannot write 15693 | USB CDC CLI (meant for people); protobuf RPC has **no NFC messages**; firmware 1.5.1 |
| Android | NfcA/B/F/V, MifareClassic | optional per device | `NfcA.transceive` takes whole bytes and adds CRC, so no Gen1a | phone app |
| iOS Core NFC | 14443, 15693 (incl. custom commands), 18092 | **no Crypto1** | no | phone app |

Host stacks: pcsc-lite 2.5.4 (2026-11-18, BSD), pyscard 2.3.2 (2026-10-27,
LGPL-2.1).

libnfc (LGPL-3.0) has the drivers `acr122_pcsc`, `acr122_usb`, `acr122s`,
`arygon`, `pcsc` (generic), `pn532_i2c`/`spi`/`uart`, `pn53x_usb` and
`pn71xx`, but none for RC522, PN5180 or ST25R. Last release 1.8.0
(2020-05-22), last commit 2025-03-05: effectively unmaintained.

## Arduino and C++ libraries

| Library | Last release | License | Status |
|---|---|---|---|
| miguelbalboa/rfid | 1.4.12 (2025-02-17) | Unlicense | README: "Feature status: complete freeze", maintained "sporadically" |
| OSSLibraries/Arduino_MFRC522v2 (SPI and I²C) | 2.0.6 (2024-12-25) | LGPL-2.1 | badge "maintained-very rarely"; last commit 2026-01-04 |
| libdriver/mfrc522 (generic C) | v1.0.10 (2026-10-25) | MIT | active |
| abobija/esp-idf-rc522 (ESP-IDF only) | 4.0.1 (2026-09-15) | Apache-2.0 | active |
| adafruit/Adafruit-PN532 | 1.3.4 (2025-02-18) | BSD | `sendCommandCheckAck` is public, so raw commands are possible |
| Seeed-Studio/PN532 | v1.1.0 (2026-09-24) | BSD-3 (GitHub detection) | active (2026-10-11) |
| elechouse/PN532 | no releases | no license file | library code last changed 2018-09-13 |
| ATrappmann/PN5180-Library | none | LGPL-2.1 | **archived** (last commit 2021) |
| tueddy/PN5180-Library | 2.3.7 (2025-09-01) | LGPL-2.1 | 14443 and 15693; no MFC auth wrapper |
| ElectronicCats-PN7150 (PN7150 and PN7160) | v3.1.1 (2025-12-04) | MIT | active |
| stm32duino/ST25R3916 (with NFC-RFAL 2.0.2) | 2.1.0 (2026-08-31) | ST SLA0052 (proprietary) | active |
| m5stack/M5Unit-NFC (ST25R3916; software Crypto1, SLIX2) | 0.2.0 (2026-12-01) | MIT | active |
| m5stack/M5Unit-RFID (WS1850S / MFRC522) | 0.2.1 (2026-09-28) | MIT | active |
| adafruit/Adafruit_MFRC630 | 1.1.3 (2025-04-01) | MIT | – |

## Microcontrollers

| MCU / board | SRAM / flash | Radio | USB | Arduino core (latest) |
|---|---|---|---|---|
| ESP8266 (D1 mini) | about 50 kB heap and data in STA mode (DS v7.1 §3.1); 4 MB flash | Wi-Fi | bridge chip (Wemos links a CH340 driver); DTR/RTS drive GPIO0/EN | esp8266/Arduino 3.1.2 (**2023-03-20**), commits until 2026-11; **ESP8266EX is NRND** (DS v7.1, 2025-11) |
| ESP32 | 520 KB SRAM | Wi-Fi, BT 4.2 and BLE | bridge; DTR/RTS auto-reset | arduino-esp32 4.0.0 (2026-11-19) |
| ESP32-C3 | 400 KB | Wi-Fi, BLE 5 | USB-Serial/JTAG (TRM v1.4 Table 30.3-2): RTS=1/DTR=0 resets, both set does nothing; DevKitM-1 uses a bridge | 4.0.0 |
| ESP32-S3 | 512 KB | Wi-Fi, BLE 5 | OTG and USB-Serial/JTAG | 4.0.0 |
| ESP32-S2 / C6 / H2 | 320 / 512 / 320 KB | S2 Wi-Fi only; C6 Wi-Fi 6, BLE, 802.15.4; H2 BLE and 802.15.4, no Wi-Fi | USB-Serial/JTAG (C6, H2) or OTG (S2) | 4.0.0; ESP32-S2FH2 is EOL |
| Arduino Nano ESP32 | 512 KB and 8 MB PSRAM | Wi-Fi, BLE | native TinyUSB CDC, writes only with DTR | arduino-esp32 4.0.0 |
| RP2040 Pico / Pico W | 264 kB / 2 MB | W: 802.11n and BT 5.2 | native CDC; no reset on open; 1200 bit/s opens the boot loader; **writes only with DTR** unless `ignoreFlowControl()` (arduino-pico `docs/serial.rst:70-79`) | arduino-pico 6.4.0 (2026-11-17); ArduinoCore-mbed 4.6.0 (2026-05-28) |
| RP2350 Pico 2 W | 520 kB / 4 MB | 802.11n and BT 5.2 | as RP2040 | arduino-pico 6.4.0 |
| ATmega328P Uno / Nano | 2 KB SRAM; 32 KB flash (Uno 32256 B usable, Nano 30720 B) | – | Uno: ATmega16U2; DTR resets via 100 nF, so **every port open resets**, and the boot loader eats the first bytes for about 0.5 s | ArduinoCore-avr 1.8.8 (2026-05-21) |
| Uno R4 Minima / WiFi | 32 KB / 256 KB | WiFi model: ESP32-S3 | Minima native USB; on the WiFi the ESP32-S3 is the USB bridge and ignores DTR | ArduinoCore-renesas 1.6.0 (2026-06-03) |
| ATmega32U4 | 2.5 KB / 32 KB | – | native CDC, sends only with DTR | avr 1.8.8 |
| STM32F103 / F401 / F411 | 20 / 64-96 / 128 KB | – | native USB | stm32duino 3.1.0 (2026-11-12); WeAct F401 **discontinued** |
| nRF52840 (XIAO, Feather) | 256 KB / 1 MB | BLE 5.4, 802.15.4 | native, DTR required | Adafruit 1.7.0 (2025-05-30) |
| SAMD21 XIAO | 32 / 256 KB | – | native | Seeed SAMD v1.8.6 (2026-05-21) |
| Teensy 4.x | 1024 KB | – | native 480 Mbit/s, no DTR check | Teensyduino 1.62 (2026-06-18) |

Linux single-board computers (e.g. Klipper printer hosts): the kernel has
`drivers/nfc/pn533` (PN532 over I²C/UART); libnfc has PN532 UART/I²C/SPI
drivers; nfcpy v1.0.4 (2022) supports the PN532 only over UART;
Adafruit_CircuitPython_PN532 2.4.9 (2026-04, MIT). RC522 Python libraries
are stale (2019-2023). No maintained PN5180 path was found.

## Serial link

- ESP8266 core 3.1.2 has a 256-byte UART receive buffer by default
  (`cores/esp8266/HardwareSerial.cpp:41`, `_rx_size(256)`); our firmware
  does not enlarge it (`firmware/esp/OmniSpool/OmniSpool.ino:1534` only
  calls `begin(115200)`).
- arduino-esp32 4.0.0 drops USB-Serial/JTAG input when its receive queue
  (256 bytes by default) is full (`cores/esp32/HWCDC.cpp:381`, `:652`); our
  firmware sizes it for one line (`OmniSpool.ino:1536`).
- Our firmware drops a line that grows beyond 8192 characters
  (`OmniSpool.ino:365`).
- Opening the port of the D1 mini under Linux does not reset it: no
  `ready` arrives, so the app pings after connecting (measured twice,
  see [firmware/PROTOCOL.md](../../firmware/PROTOCOL.md)).
- Several native-USB cores send nothing until the host asserts DTR:
  arduino-pico, TinyUSB (Nano ESP32), ATmega32U4, nRF52.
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

Conclusions drawn from the tables above, not tested:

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
- An ATmega328P build stays small: ArduinoJson 6, short lines, no Bambu
  functions (as planned in [ROADMAP.md](../../ROADMAP.md)).

See [tag-formats.md](tag-formats.md#what-a-reader-must-be-able-to-do) for
the reader operations each tag format needs.

## Open questions

- WS1850S raw framing (7-bit frames, CRC off).
- PN7150/PN7160: 7-bit frames and CRC off through NCI.
- Lifecycle status of ST25R39xx, MFRC522, PN5180 and PN533 (vendor pages
  did not answer).
- Largest JSON document ArduinoJson can handle on an ATmega328P.
- Whether ESP32-S3, C6 and H2 behave like the C3 for RTS=1/DTR=0.

## Sources

- NXP data sheets: MFRC522 Rev 3.9, PN5180 Rev 3.6, PN7150 Rev 4.2,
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
- GitHub repositories as named in the tables (release dates via the GitHub
  API): https://github.com/RfidResearchGroup/proxmark3,
  https://github.com/RfidResearchGroup/ChameleonUltra,
  https://github.com/nfc-tools/libnfc, https://github.com/miguelbalboa/rfid,
  https://github.com/bblanchon/ArduinoJson,
  https://github.com/earlephilhower/arduino-pico,
  https://github.com/esp8266/Arduino, https://github.com/espressif/arduino-esp32
- https://arduinojson.org/v7/how-to/upgrade-from-v6/ and
  https://arduinojson.org/v7/how-to/reduce-memory-usage/
