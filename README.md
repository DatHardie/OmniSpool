# OmniSpool

OmniSpool reads and writes the RFID/NFC tags on 3D-printing filament spools.
It is a Qt 6 desktop program plus firmware for a small USB reader (an ESP8266
with an RC522 module; ESP32 chips are experimental).

![OmniSpool main window](docs/screenshots/main-window.png)

> **Status:** early development, version 0.0.1. Formats, protocol and UI can
> still change. Planned work is listed in [ROADMAP.md](ROADMAP.md).

> **AI assistance:** OmniSpool is developed with AI assistance (Claude Code).
> Commits with AI help carry an `Assisted-by:` trailer and, from 2026-12-04
> on, `Co-authored-by:` ([CONTRIBUTING.md §8](CONTRIBUTING.md#8-commits-and-pull-requests)).

## Contents

- [What it does](#what-it-does)
- [Supported tags](#supported-tags)
- [Hardware](#hardware)
- [Getting started](#getting-started)
- [Using OmniSpool](#using-omnispool)
- [Command line](#command-line)
- [Building](#building)
- [Tests](#tests)
- [Data sources](#data-sources)
- [Project layout](#project-layout)
- [Contributing](#contributing)
- [License](#license)

## What it does

Each tag system has its own tab:

| Tab | What it does | State |
|-----|--------------|-------|
| **Spoolman** | Links a tag's UID to a spool on a [Spoolman](https://github.com/Donkie/Spoolman) server and finds the spool or filament of a tag (native tags, Spoolman 0.27.0 or newer). | works with Spoolman 0.27.1 (tested 2026-12-12 against a local container: link, move, unlink, find); 0.26.1 is refused as too old |
| **OpenSpool** | Writes and reads filament data in the [OpenSpool](https://github.com/spuder/OpenSpool) format (JSON as an NDEF record) on NTAG21x and MIFARE Classic 1K/4K tags. Optional write protection by password or permanent lock. | MIFARE Classic 1K: write, read, password and its removal work (tested); NTAG, 4K and permanent lock implemented, not tested |
| **OpenPrintTag** | [OpenPrintTag](https://openprinttag.org) tags (NFC-V). Needs another reader chip than the RC522. | planned; Diagnostics recognizes the tags with a PN5180, CLRC663, PN7150 or PN7160 (not tested on hardware) |
| **Bambu Lab** | Reads original Bambu Lab tags; writes a clone of a known tag onto a magic card (Gen 4 GTU, UFUID, FUID, Gen 2/CUID). | reading an original tag and saving its dump works (tested, one tag); cloning onto a Gen 2/CUID card and the AMS check work (tested, one card); other magic cards not tested |
| **Diagnostics** | Tag info with magic card detection, tag analysis (content, keys, access bits in plain text), sector scan of MIFARE Classic tags, NTAG details, reset of MIFARE Classic and NTAG tags, reading NFC-V tags and writing single blocks, ping, key derivation, raw console. | ping, sector scan, tag info with magic card detection, tag analysis and reset of MIFARE Classic 1K work (tested; magic cards: one Gen 2/CUID card); other magic cards, NTAG details, NTAG reset, NFC-V and the rest implemented, not tested; more planned |

"Tested" means: run by us on an AZ-Delivery NodeMCU Lolin V3 (ESP8266MOD 12-F, CH340) with an RC522 (firmware 11 on
2026-12-03, firmware 12 on 2026-12-04, firmware 14 on 2026-12-10). Everything else is covered by automated tests against a
simulated reader or server only (see [Tests](#tests)).

The filament choices come from the open
[SpoolmanDB](https://github.com/Donkie/SpoolmanDB) (87 manufacturers, with
print temperatures, spool weights and diameters where available). The Bambu
Lab tab uses a collection of 9536 original tag dumps. Both are shipped in
`data/`, see [Data sources](#data-sources).

The interface is English; *Language → Deutsch* switches to German (after a
restart). By default the system language is used.

## Supported tags

The RC522 reads ISO/IEC 14443-A tags. OmniSpool supports every mode that is
technically possible for a chip; a tag that does not fit a mode is rejected
with a message that says why. **Diagnostics → Tag info** shows which modes fit
the tag on the reader.

✅ works (tested by us on hardware) · ☑️ implemented, not tested ·
❌ not possible (reason given) · ⏳ planned

| Tag | Spoolman | OpenSpool | Bambu Lab | Diagnostics |
|-----|----------|-----------|-----------|-------------|
| NTAG215, NTAG216 | ☑️ UID | ☑️ read, write, protect | ❌ not MIFARE Classic | ☑️ tag info, NTAG details |
| NTAG213 | ☑️ UID | ☑️ if the data fits (144 bytes) | ❌ | ☑️ tag info, NTAG details |
| NTAG21x of other vendors (e.g. Feiju) | ☑️ UID | ☑️ as NTAG21x | ❌ | ☑️ tag info, NTAG details |
| MIFARE Classic 1K/4K, UID fixed | ☑️ UID | ✅ read, write, password (1K); ☑️ 4K, permanent lock (NXP AN1304)¹ | ❌ UID cannot be changed | ✅ sector scan, tag info (1K) |
| MIFARE Mini | ☑️ UID | ❌ OmniSpool writes NDEF only on 1K/4K | ❌ | ☑️ sector scan, tag info |
| Bambu Lab original (MIFARE Classic 1K, FM11RF08S) | ☑️ UID | ❌ sectors are read-only | ✅ read (one tag); write never, see below | ☑️ sector scan, tag info |
| Magic Gen 4 GTU (1K, 4-byte UID) | ☑️ UID | ☑️ as MIFARE Classic¹ | ☑️ clone target | ☑️ tag info |
| Magic UFUID / USCUID (1K) | ☑️ UID | ☑️ as MIFARE Classic¹ | ☑️ clone target, sealed after writing | ☑️ tag info |
| Magic FUID (1K) | ☑️ UID | ☑️ as MIFARE Classic¹ | ☑️ clone target, UID only once | ☑️ tag info |
| Magic Gen 2 / CUID (1K) | ☑️ UID | ✅ as MIFARE Classic¹ (one card) | ✅ clone target with warning² (one card) | ☑️ tag info |
| Magic Gen 1a/1b (1K) | ☑️ UID | ☑️ as MIFARE Classic¹ | ❌ the AMS rejects them³ | ☑️ tag info |
| Magic Gen 3, GDM | ☑️ UID | ☑️ as MIFARE Classic¹ | ⏳ not implemented | ☑️ tag info |
| MIFARE Ultralight, other Type 2 tags | ☑️ UID | ⏳ | ❌ | ☑️ tag info |
| NFC-V / ISO 15693 (ICODE SLIX2, ST25DV, OpenPrintTag)⁴ | ☑️ UID | ❌ not NTAG or MIFARE Classic | ❌ | ☑️ tag info, memory, write a block |

¹ Of the known OpenSpool readers, only OpenSpool's ESPHome firmware reads
MIFARE Classic tags; with a 7-byte UID only from ESPHome 2026.10.0 on.
² The AMS can write to block 0 of Gen 2 cards and make them unusable
([RFID Tag Guide issue #41](https://github.com/Bambu-Research-Group/RFID-Tag-Guide/issues/41)).
OmniSpool checks whether block 0 of the clone still accepts writes (see
[Bambu Lab](#bambu-lab)).
³ The AMS checks whether a tag answers the Gen 1 backdoor command 0x40
([RFID Tag Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide)).
⁴ Not with an RC522: needs a reader chip with ISO 15693, so far the PN5180
(firmware 33), the CLRC663 (firmware 34), the PN7150 and the PN7160
(firmware 35).

OmniSpool needs reader firmware 32 (protocol 16) or newer; with older
firmware it only offers the update.

## Hardware

Working today: **ESP8266** with an **RC522
(MFRC522, SPI)** module, connected over USB. The reader
may also sit on I²C (M5Stack RFID2 with WS1850S, or an RC522 changed for
I²C); for readers that offer both, the sidebar chooses the bus, and the app
sends the chosen pins and I²C address (not tested on hardware). A
[PN532](#pn532) or [CLRC663](#clrc663) module works on SPI or I²C, a
[PN5180](#pn5180) on SPI, a [PN7150 or PN7160](#pn7150-and-pn7160) on I²C
(PN7160 also SPI) and an [ST25R3916](#st25r3916) on SPI or I²C, all
listed as *(experimental)*. The same firmware is built for
the [ESP32 family](#esp32-family), the
[Raspberry Pi Pico](#raspberry-pi-pico), [Arduino boards](#arduino-boards)
[maker boards](#maker-boards) (SAMD21, SAMD51, nRF52840, Due, Black
Pill) and [toolhead boards](#toolhead-boards) (BTT, FYSETC, LDO, Mellow,
MKS); support there is **experimental**, not tested on hardware yet. The
sidebar picks the microcontroller in two lists, chip maker and chip; the
boards appear under the maker of their chip (Uno, Nano, Mega, Leonardo,
Nano Every, the SAMD boards and the Due: Microchip; Uno R4: Renesas;
nRF52840: Nordic Semiconductor; Black Pill and STM32 toolhead boards:
STMicroelectronics; RP2040 toolhead boards: Raspberry Pi). The search
field above them finds a board or chip across all makers, e.g. *Uno*,
*Pico*, *XIAO* or *D1 mini*. The readers ACR122U,
Proxmark3 Easy and Chameleon Ultra are listed as *planned*. ACR122U (PC/SC), Proxmark3 and Chameleon
Ultra have their own firmware; OmniSpool will talk to them directly from the
program, without OmniSpool firmware.

Wiring NodeMCU / D1 mini ↔ RC522 (both boards label the pins D0–D8 the same way):

| NodeMCU / D1 mini | RC522 | Note |
|---------|-------|------|
| D5 (GPIO14, SCK) | SCK | |
| D6 (GPIO12, MISO) | MISO | |
| D7 (GPIO13, MOSI) | MOSI | |
| D8 (GPIO15) | SDA (SS) | boot pin, must be LOW at power-up |
| D3 (GPIO0) | RST | boot pin, must be HIGH at power-up |
| 3V3 (NodeMCU: 3V) | 3.3V | **never 5 V** |
| GND (NodeMCU: G) | GND | |

### PN532

**Experimental**, not on 8-bit AVR boards; tested
with a chip model only, **not tested** on hardware. Same pins as the RC522
without RST (SPI), or SDA and SCL (I²C, address 0x24, fixed). Elechouse
PN532 V3: switch 1 OFF, 2 ON for SPI, 1 ON, 2 OFF for I²C; VCC
3.3–5 V, on 3.3 V boards 3.3 V. The app keeps magic card functions off
for the PN532 (magic card detection, AMS check, Bambu clones on cards it
has not identified, block 0 repair) until it is tested on hardware.

### CLRC663

**Experimental**, also MFRC630 and MFRC631, not on
8-bit AVR boards; tested with a chip model only, **not tested** on
hardware. Same pins as the RC522 without RST (SPI), or SDA and SCL (I²C,
address 0x28–0x2B). Elechouse CLRC663 V1: switch 1 OFF, 2 OFF for SPI,
1 ON, 2 ON for I²C; address 0x2B unless J1 or J2 is bridged; 5 V on pin
5V. Pin 3V3 is a logic supply input in the module's schematic and a
regulator output in its manual: measure it with only 5 V connected before
wiring it. The firmware never writes the chip's EEPROM, which holds the
interface and I²C address settings. Magic card functions stay off as for
the PN532. Since firmware 34 the CLRC663 also reads and writes NFC-V tags
(ISO 15693), the MFRC630 and MFRC631 do not.

### PN5180

**Experimental**, not on 8-bit AVR boards; tested
with a chip model only, **not tested** on hardware. SPI with two more
lines: BUSY and RST (RESET_N, required, the module has no pull-up). The
app proposes as BUSY the first pin that has no other role and is no boot
pin (NodeMCU: D0); the firmware only uses a PN5180 that the app or
`--reader-setting` names. Supply (PN5180 data sheet Rev. 4.3, Tables 124
and 128): 5 V for the RF driver, up to 250 mA, and 3.3 V for the logic,
about 40 mA; signals at 3.3 V, so 5 V boards need a level shifter. The
sidebar names the board's 5 V pin where it differs from the connector
(FYSETC H36 V1.3: P3-1) and what a board needs first (Nano 33 IoT:
solder bridge SJ1; MKR WiFi 1010: measure pin 5V, its documents
disagree). Magic card functions stay off as for the PN532. Since firmware
33 it also reads and writes NFC-V tags (ISO 15693).

### PN7150 and PN7160

**Experimental**, not on 8-bit AVR boards; tested
with a model of the chips only, **not tested** on hardware. Both speak
NCI: PN7150 on I²C, PN7160 and PN7161 on I²C or SPI (two chip variants),
I²C address 0x28–0x2B. Two more lines are required: IRQ and VEN (the
Elechouse modules have no pull resistor on VEN); the app proposes pins,
and the firmware only uses these chips when the app or `--reader-setting`
names them. The firmware never changes the chip's stored configuration
(its EEPROM allows 300 000 writes), so on a PN7160 module the stored RF
supply setting must fit the VANT voltage. Elechouse PN7160 module: VDD
3.3 V, VANT 3.3 V or 5 V, no I²C pull-ups on the module; its schematic
shows a 0 Ω bridge R25 between VDD and VANT, so check that the two are
not connected before applying 5 V. These chips add parity and CRC
themselves: magic card functions are not possible with them. Since
firmware 35 they also read and write NFC-V tags (ISO 15693). By default
they look for tags once per second, so finding one can take that long.

PN7150: after NXP UM10936 and NCI 1.0. PN7160: NXP UM11495 names no NCI
2.0 message formats; three details follow the Electronic Cats PN7150
library 3.1.1 and are not checked against the NCI 2.0 specification: the
CORE_INIT command (`Electroniccats_PN7150.cpp:222`), the layout of the activation
notification (`Electroniccats_PN7150.cpp:1308-1317`) and status 0x14 after a 4-bit
ACK (`ISO14443-3A_write_block.ino:50`).

### ST25R3916

**Experimental**, not on 8-bit AVR boards; tested
with a model of the chip only, **not tested** on hardware. ST25R3916 and
ST25R3916B on SPI or I²C (address 0x50): the Elechouse modules (5 V
supply, 3.3 V signals; SPI as delivered, I²C after closing the solder pad
"I2C") and the M5Stack NFC Unit (I²C, 5 V, no IRQ pin). The firmware
finds the chip by itself, as the last one on each bus. The IRQ line is
optional: without it the firmware asks the chip over the bus. The
firmware lets the chip measure its supply and switches to 3.3 V operation
only for a reading of 2.4 to 3.6 V. The chip has no MIFARE Classic
cipher: Crypto1 runs in the firmware (adapted from M5Unit-NFC, MIT, see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)). Magic card functions
stay off as for the PN532.

After the ST data sheets DS12484 Rev 8 and DS13541 Rev 11. Two details
are not in them and follow M5Unit-NFC 0.2.0
(`unit_ST25R3916_nfca.cpp:342-372`): from where the chip counts a
collision position and how it aligns the first byte after a split byte.
They matter only with two tags on the reader.

### ESP32 family

**Experimental**: the sidebar lists these chips as *(experimental)*, since
the firmware is not tested on hardware yet. One firmware per chip, built with arduino-esp32 4.0.0 for the generic
"Dev Module" board of each chip (4 MB flash). It listens on UART0 (the
USB-serial chip of most boards) and, on chips with a USB-Serial/JTAG port
(ESP32-S3, -C3, -C5, -C6, -H2, -P4, -S31), also on the chip's own USB port,
and answers on the port the command came from. ESP32 and ESP32-S2 use UART0
only. ESP32-C2 and ESP32-C61 are not built: the Arduino core supports them
only as an ESP-IDF component
([arduino-esp32 README](https://github.com/espressif/arduino-esp32#supported-chips)).

Wiring (GPIO numbers; 3.3 V and GND as for the ESP8266):

| Chip | SDA (SS) | SCK | MOSI | MISO | RST | Boot pins (level at power-up) |
|------|---------:|----:|-----:|-----:|----:|-------------------------------|
| ESP32 | 5 | 18 | 23 | 19 | 4 | GPIO0 HIGH, GPIO12 LOW |
| ESP32-S2 | 34 | 36 | 35 | 37 | 4 | GPIO0 HIGH, GPIO45 LOW |
| ESP32-S3 | 10 | 12 | 11 | 13 | 4 | GPIO0 HIGH, GPIO45 LOW |
| ESP32-C3 | 7 | 4 | 6 | 5 | 3 | GPIO2 and GPIO9 HIGH |
| ESP32-C5 | 6 | 10 | 8 | 9 | 4 | GPIO28 HIGH |
| ESP32-C6 | 18 | 21 | 19 | 20 | 3 | GPIO9 HIGH |
| ESP32-H2 | 0 | 10 | 25 | 11 | 4 | GPIO9 HIGH |
| ESP32-P4 | 26 | 36 | 32 | 33 | 4 | GPIO35 HIGH |
| ESP32-S31 | 37 | 40 | 38 | 39 | 4 | GPIO61 HIGH |

The SPI pins are the defaults of the Arduino core
(`variants/<chip>/pins_arduino.h`). RST is a free GPIO that is no strapping,
flash, PSRAM, USB or UART0 pin and no default SPI or I²C pin (data sheets,
section 3; ESP-IDF v6.1.1 GPIO documentation). On the ESP32-C3 GPIO4 is SCK
and on the ESP32-C6 a strapping pin, so both use GPIO3. The last column
lists the levels the SPI boot mode needs; GPIO12 (ESP32) and GPIO45 (S2, S3)
select the flash voltage, LOW = 3.3 V. The sidebar offers only the
remaining GPIOs and warns about boot pins.

Tested (2026-12-11): all nine firmwares compile with arduino-esp32 4.0.0.
In Espressif's QEMU (esp-develop-9.2.2-20261109), without RC522 and over
UART0, these pass on the ESP32, -S3, -C3, -H2 and -P4: start-up message,
ping, `bambukdf` against an independent HKDF, invalid JSON, unknown
command, invalid UID, unknown reader, `select` without reader (`no_tag`)
and a too long line. On the ESP32 the reply to the too long line came only
after the next byte. On the -C5 and -C6 a command was only processed once
more input followed; they passed with 130 spaces after each command. QEMU
has no ESP32-S2 and -S31. The RC522 and flashing from the app are **not
tested** on any ESP32 chip, the USB-Serial/JTAG port only on the -C3 (below).

On hardware (2026-12-14), firmware 23 was written with esptool-js 0.7.1
through Chrome's Web Serial on Windows onto an ESP32-D0WDQ6 board with a
CP2102: the automatic reset into the boot loader did not work there (no
reaction to RTS), so BOOT and EN were pressed by hand; flash MD5 verified,
after EN the firmware started. Without a reader: `ready` and `ping` with
`"readers":[]`, `scan` and `cfgset` answer `no_reader`, invalid settings
(input-only pin 34, SDA equal to SCL, unknown chip) `invalid_argument`.
Firmware 23 accepted the flash pin GPIO6 as SS in `cfgset`; the chip then
restarted through its watchdog. Since firmware 24 the ESP32 family refuses
the pins the app does not offer (flash, PSRAM, USB, UART0) with
`invalid_argument`. Tested in QEMU on the ESP32, -S3, -C3, -C5, -C6, -H2
and -P4 with every such pin as `ss`, `rst`, `sda` and `scl`; firmware 23
fails this test. On the same board firmware 24 (flashed in download mode,
restarted with EN) refused GPIO6–11, 16, 17, 1, 3 and 34 as `ss`, `rst`,
`sda` or `scl` without restarting. A second board (ESP32-D0WD-V3, CH340)
entered the boot loader and restarted by itself; firmware 24 gave the same
results there. An ESP32-C3 (QFN32, revision 0.4) was flashed the same way
over its USB-Serial/JTAG port without pressing a button, restarted by
itself and answered over that port; firmware 24 refused GPIO12–21 and 22
as `ss`, `rst`, `sda` or `scl` without restarting. -S2 and -S31: **not
tested** (no QEMU).

Firmware 16 refuses a `bambukdf` UID longer than 16 bytes with
`invalid_argument`; earlier firmware overflowed a buffer. Tested
(2026-12-11) in QEMU on the ESP32 and -C3: 2- to 16-byte UIDs give the
documented keys; 17 bytes, 33 hex digits and 2000 bytes are refused and the
reader keeps running. Firmware 14 crashed there with 2000 bytes and
restarted. On the NodeMCU firmware 16 was flashed from the app and reports
v16 (2026-12-11); the refusal of long UIDs is **not tested** there.

### Raspberry Pi Pico

**Experimental**: the sidebar lists the boards as *(experimental)*, since
the firmware is not tested on hardware yet. Two firmwares, built with
arduino-pico 6.5.0: *RP2040 (Pico / Pico W)* and *RP2350 (Pico 2 / Pico 2
W)* under *Raspberry Pi*, the latter for the ARM cores. The W boards run
the same firmware; Wi-Fi and Bluetooth are not used. The firmware listens on
the board's USB port and also sends when the computer does not set DTR
(`Serial.ignoreFlowControl()`, arduino-pico `docs/serial.rst`).

Wiring (GP numbers; 3V3(OUT) to 3.3V, GND to GND):

| Board | SDA (SS) | SCK | MOSI | MISO | RST |
|-------|---------:|----:|-----:|-----:|----:|
| Pico, Pico W, Pico 2, Pico 2 W | GP17 | GP18 | GP19 | GP16 | GP20 |

The SPI pins are the SPI0 defaults of arduino-pico
(`variants/rpipico/pins_arduino.h`, `variants/rpipico2/pins_arduino.h`).
GP23, GP24, GP25 and GP29 are wired on the board (power supply, VBUS and
VSYS sensing, LED; on the W boards the radio chip; pico-sdk 2.3.1
`boards/pico.h`, `pico_w.h`, `pico2.h`, `pico2_w.h`); the sidebar does not
offer them.

Tested (2026-12-11): both firmwares compile with arduino-pico 6.5.0. Every
block of the RP2040 UF2 carries the RP2040 family ID; the RP2350 UF2 has
one absolute block, all others carry the RP2350 ARM family ID (pico-sdk
`boot/uf2.h`). In the emulator [rp2040js](https://github.com/wokwi/rp2040js)
1.4.3, without RC522 and over the USB port, with the boot ROMs B1 and B2
(release files of raspberrypi/pico-bootrom-rp2040), the RP2040 firmware
passes: start-up message, ping, `bambukdf` against an independent HKDF for
2- to 16-byte UIDs, refusal of 17 bytes, 33 hex digits, 2000 bytes and
non-hex UIDs, invalid JSON, unknown command, unknown reader, `select`
without reader (`no_tag`), a 9000-character line, no restart. rp2040js has
no RP2350; that firmware is only compiled. On hardware (2026-12-14), the
RP2040 UF2 of firmware 24 was copied by hand to the `RPI-RP2` drive of a
Pico on Windows; over the USB port (Chrome's Web Serial) the firmware
answered `ready`, ping, `scan` (`no_reader`), an unknown command, invalid
reader settings (`invalid_argument`) and valid ones (`no_reader`), without
restarting. The RC522, the RP2350 and flashing from the app are **not
tested** on hardware.

### Arduino boards

**Experimental**, not tested on hardware: Uno and Nano (ATmega328P), Mega
2560, Leonardo (ATmega32U4), Nano Every (ATmega4809), Uno R4 Minima and Uno
R4 WiFi (RA4M1). The app flashes them with avrdude, dfu-util (R4 Minima)
or bossac (R4 WiFi), shipped next to it. Leonardo and Nano Every need a
1200-baud reset first; the app does it itself, since avrdude's `-r` needs
libserialport, which the Linux release of avrdude 8.3 lacks. For the
Leonardo it then waits for the boot loader's port.

| Board | SDA (SS) | SCK | MOSI | MISO | RST |
|-------|---------:|----:|-----:|-----:|----:|
| Uno, Nano, Nano Every, Uno R4 | D10 | D13 | D11 | D12 | D9 |
| Mega 2560 | 53 | 52 | 51 | 50 | 5 |
| Leonardo | D10 | ICSP-3 | ICSP-4 | ICSP-1 | D9 |

The RC522 runs at 3.3 V: on the 5 V boards it needs a level shifter on
SDA, SCK, MOSI and RST.

### Maker boards

**Experimental**, not tested on hardware. One firmware per board:

| Board | Chip | Arduino core | Flashing |
|-------|------|--------------|----------|
| Adafruit Feather M0 Express, QT Py M0 | SAMD21 | Adafruit SAMD 1.7.17 | UF2 |
| Seeed XIAO SAMD21 | SAMD21 | Seeed SAMD 1.8.6 | UF2 |
| Arduino MKR WiFi 1010, Nano 33 IoT | SAMD21 | Arduino SAMD 1.8.14 | bossac |
| Adafruit Feather M4 Express, ItsyBitsy M4 Express, Metro M4 Express | SAMD51 | Adafruit SAMD 1.7.17 | UF2 |
| Adafruit Feather nRF52840 Express | nRF52840 | Adafruit nRF52 1.7.0 | UF2 |
| Seeed XIAO nRF52840 and XIAO nRF52840 Sense | nRF52840 | Seeed nRF52 1.1.13 | UF2 |
| Arduino Due, Programming Port | SAM3X8E | Arduino SAM 1.6.12 | bossac |
| WeAct Black Pill F401CC, F411CE | STM32F401, STM32F411 | STM32 3.1.0, `usb=CDCgen` | dfu-util |

Wiring (labels as printed on the board; all boards run at 3.3 V, the
reader takes 3.3 V from the board):

| Board | SDA (SS) | SCK | MOSI | MISO | RST | I²C SDA / SCL |
|-------|----------|-----|------|------|-----|---------------|
| Feather M0, Feather M4, Feather nRF52840 | D10 | SCK | MO | MI | D11 | SDA / SCL |
| QT Py M0 | A3 | SCK | MO | MI | A2 | SDA / SCL |
| XIAO SAMD21, XIAO nRF52840 | D3 | D8 | D10 | D9 | D2 | D4 / D5 |
| MKR WiFi 1010 | D4 | D9 | D8 | D10 | D5 | D11 / D12 |
| Nano 33 IoT | D10 | D13 | D11 | D12 | D9 | A4 / A5 |
| ItsyBitsy M4 | D10 | SCK | MO | MI | D9 | SDA / SCL |
| Metro M4 | D10 | ICSP-3 | ICSP-4 | ICSP-1 | D9 | SDA / SCL |
| Due | D10 | SPI-3 | SPI-4 | SPI-1 | D9 | D20 / D21 |
| Black Pill | A4 | A5 | A7 | A6 | B0 | B7 / B6 |

The pins come from the core variants (`variant.cpp`) and the makers' pinout
pages. The sidebar offers only header pins and names them as printed, with
the Arduino pin number that `cfgset` takes. Board notes:
- Feather M0 Express: D9 carries the battery voltage divider, so RST is on
  D11 on all Feathers.
- QT Py and XIAO share one footprint; the XIAO core's `SS` is SDA, so SS is
  on D3.
- MKR WiFi 1010: D13/D14 go to the Wi-Fi module and are not offered; the
  I²C bus also carries the charger chip (0x6B).
- Nano 33 IoT: A4/A5 also carry the IMU and the crypto chip; A4–A7 also go
  to the Wi-Fi module.
- ItsyBitsy M4: D5 is an output-only level shifter and is not offered.
- Metro M4, Due: SPI only on the 6-pin header; pin 2 there is 5 V.
- Due: D0/D1 carry the Programming Port and are not offered.
- Black Pill: `cfgset` takes the core's pin index (A4 = 4, B0 = 16; the
  macros `PA0`–`PB1` are 192 and up). PA11/PA12 (USB), PA13/PA14 (SWD) and
  C14/C15 (crystal) are not offered; A0 carries the KEY button.

Flashing from the app:
- UF2 boards: OmniSpool makes the UF2 file itself from the shipped `.bin`
  (SAMD) or `.hex` (nRF52), with the chip's UF2 family, and refuses data
  outside the application area (SAMD21 from 0x2000, SAMD51 from 0x4000,
  Feather nRF52840 from 0x26000, XIAO nRF52840 from 0x27000, each up to the
  core's maximum size). **Other file...** takes `.uf2`, `.bin` and `.hex`.
  The drive is recognized by its `Board-ID`; several boot loader versions
  are accepted (Feather M0 before and after uf2-samdx1 7d17cf4, Feather
  nRF52840 revD/revE, XIAO nRF52840 Seeed and upstream). The SAMD boards
  restart into the boot loader on the 1200-baud reset. On the nRF52840
  boards that reset starts serial DFU only (Adafruit_nRF52_Bootloader), so
  press reset twice quickly before flashing.
- MKR WiFi 1010, Nano 33 IoT: 1200-baud reset, wait for the boot loader
  port (USB ID 2341:0054 or 2341:0057), bossac with `--offset=0x2000`
  (bossac 1.9; the core's bossac 1.7 had it built in), then wait for the
  sketch port.
- UF2 and DFU boards: the selected port is used only if its USB ID fits the
  board, STM32 boards never use it; see the Pico above for the drives.
- Due: through the Programming Port; on the 1200-baud reset its ATmega16U2
  erases the SAM3X and resets it (`Arduino-usbserial.c`), after 1 s bossac
  writes the firmware (`-U0 -e -w -v -b`; `platform.txt` has `-U false`,
  which bossac 1.9 refuses).
- Black Pill: hold BOOT0, press and release NRST, release BOOT0; then
  dfu-util writes to 0x08000000 and leaves DFU. WeAct notes that the ROM
  DFU may fail when the chip is cold (below about 25 °C).
- After flashing, OmniSpool waits for the port with the sketch's USB ID
  (UF2 boards up to 30 s; MKR WiFi 1010, Nano 33 IoT and Black Pill up to
  15 s) and connects to it; the Due keeps its port.
- Native USB ports of these cores send only while DTR is set (their CDC
  code); OmniSpool sets DTR on these ports when it opens them.

Tested (2026-12-14): all 13 firmwares build without warnings; ctest covers
the board and pin tables, the USB IDs, the flash arguments, the UF2
conversion (valid and broken `.bin`, `.hex` and `.uf2` files, wrong
family, data outside the application area), the drive search with other
boards' Board-IDs, and the reset and port sequence on a pseudo terminal.
Nothing is **tested** on hardware.

### Toolhead boards

**Experimental**, not tested on hardware. A printer's toolhead board can
run OmniSpool over USB, with the reader on one of its connectors. One
firmware per board: STM32 boards use the core's generic chip entry, RP2040
boards arduino-pico's `generic` entry (USB ID 2e8a:f00a), each with the
board's pins. Pins and parts come from the makers' schematics. The firmware
drives the heater MOSFET gate low and the CS of other chips on the reader's
SPI bus high.

| Board | Chip | Reader bus (connector) | Supply there | USB power |
|-------|------|------------------------|--------------|-----------|
| FYSETC H36 Combo V1.3 | STM32G0B1 | SPI, I²C (P2, P3) | 3.3 V | yes |
| BTT EBB SB2209 CAN, SB2240 CAN | STM32G0B1 | SPI, I²C (P18) | 5 V | jumper JP3 USB_5V |
| BTT EBB36 CAN V1.1/V1.2 | STM32G0B1 | I²C (P8) | 5 V | jumper JP3 VUSB |
| BTT EBB42 CAN V1.1/V1.2 | STM32G0B1 | SPI (P7, P8, P10), I²C (P8) | 5 V | jumper JP3 VUSB |
| BTT EBB36 Gen2, EBB42 Gen2 | STM32G0B1 | I²C (P14) | 5 V | no, needs 24 V |
| LDO Nitehawk-SB V2 | STM32G0B1 | I²C (P10) | 3.3 V | no, needs 24 V |
| FYSETC H36 Combo V2.0 | STM32G431 | I²C (P2) | 3.3 V | yes |
| BTT EBB PRO R1 | STM32H723 | SPI, I²C (FPC) | 3.3 V | no, needs 24 V |
| Mellow Fly SB2040 V3, SB2040 Pro V3 | RP2040 | I²C (JP12) | 3.3 V | yes |
| Mellow Fly SB2040 V1, V2, Pro | RP2040 | I²C (JP7) | 5 V | yes |
| Mellow Fly SHT36 V3 (also Plus, Max) | RP2040 | I²C (CN2) | 5 V | yes |
| LDO Nitehawk-SB V1 | RP2040 | I²C (IO port pads) | 3.3 V | no, needs 24 V |
| BTT EBB SB2209 USB | RP2040 | I²C (P9) | 5 V | no, needs 24 V |
| MKS THR36, THR42 | RP2040 | SPI, I²C (pads T1–T6) | none | jumper J1 USBPWR |

Wiring (connector pin and MCU pin; a 3.3 V reader on a 5 V connector
needs a 3.3 V regulator):

| Board | SDA (SS) | SCK | MOSI | MISO | RST | I²C SDA / SCL |
|-------|----------|-----|------|------|-----|---------------|
| H36 V1.3 | P3-2 PB6 | P2-5 PB3 | P2-3 PB5 | P2-4 PB4 | P3-4 PD2 | P2-4 PB4 / P2-5 PB3 |
| SB2209, SB2240 | P18-3 PA10 | P18-4 PB10 | P18-5 PB11 | P18-6 PB2 | P18-8 PA8 | P18-3 PA10 / P18-7 PA9 |
| EBB42 V1.x | P7-3 PB9 | P8-3 PB3 | P10-2 PB5 | P8-4 PB4 | P7-5 PB8 | P8-4 PB4 / P8-3 PB3 |
| EBB PRO R1 | FPC-15 PB0 | FPC-8 PC10 | FPC-10 PC12 | FPC-9 PC11 | FPC-16 PC5 | FPC-14 PB9 / FPC-13 PB8 |
| MKS THR36/42 | T2 GPIO17 | T3 GPIO18 | T4 GPIO19 | T1 GPIO16 | T5 GPIO22 | T5 GPIO22 / T6 GPIO23 |
| EBB36 V1.x | – | – | – | – | – | P8-4 PB4 / P8-3 PB3 |
| EBB36 Gen2 | – | – | – | – | – | P14-4 PA6 / P14-3 PA7 |
| EBB42 Gen2 | – | – | – | – | – | P14-4 PA10 / P14-3 PA9 |
| Nitehawk-SB V2 | – | – | – | – | – | P10-3 PB4 / P10-4 PB3 |
| H36 V2.0 | – | – | – | – | – | P2-5 PB7 / P2-4 PA15 |
| SB2040 V3 | – | – | – | – | – | JP12-3 GPIO6 / JP12-2 GPIO7 |
| SB2040 V1/V2/Pro | – | – | – | – | – | JP7-2 GPIO16 / JP7-1 GPIO17 |
| SHT36 V3 | – | – | – | – | – | CN2-3 GPIO18 / CN2-2 GPIO19 |
| Nitehawk-SB V1 | – | – | – | – | – | pad SU GPIO2 / pad FS GPIO3 |
| SB2209 USB | – | – | – | – | – | P9-4 / P9-3 (GPIO28/29 via TXS0102) |

Board notes:
- EBB36 CAN V1.x: MOSI (P10-2) runs through the endstop filter (1 kΩ,
  22 nF, 22 µs); the chip's slowest hardware SPI clock is 250 kHz (RM0444,
  SPI_CR1 BR), so this board gets I²C only. The EBB42 V1.x has no capacitor
  there (1 kΩ in series; speed not tested).
- H36 V1.3: PC13 (P2-6) can sink but not source current (DS13560), so SS is
  on P3-2. The headers have 2.0 mm pitch.
- SB2209, SB2240: ADXL345 (CS PB12) and, on the SB2240, TMC2240 (CS PA15)
  share SPI2; `cfgset` refuses these pins. How the TMC2240 behaves on the
  bus without 24 V is not known.
- H36 V2.0: the MCU's USB lines pass a switch (U10) controlled by PA2; the
  firmware drives PA2 high before it starts USB.
- STM32 boards: `cfgset` takes the core's pin index (PB3 = 19 on the G0B1);
  the sidebar shows connector, MCU pin and index.
- SB2040 V3 Max, SHT36 V3 Max: an LDC1612 answers at 0x2B on the same bus.
- SB2040 V1/V2/Pro: JP7 is the fan board header; the fan board's circuit
  is not published, so remove it.
- MKS THR36/42: arduino-pico's `mksthr36`/`mksthr42` entries put `Wire`
  (i2c0) on GPIO22/23, which are I2C1 pins, and offer 1 MB of flash while
  the schematic shows a W25Q16 (2 MB); the `generic` entry is used instead.
- EBB PRO R1: schematic and pinout image number the FPC pins in opposite
  order; check pin 1 with a continuity test.
- Boards without SPI at a connector refuse an SPI reader setting
  (`invalid_argument`) and look for the reader on I²C only.
- The eight G0B1 boards and the six RP2040 boards report the same chip and
  USB ID: the app keeps the sidebar choice, `omnispool-cli` asks for
  `--board`.

Flashing from the app:
- STM32 boards: hold BOOT (BOOT0), press and release RESET, release BOOT;
  dfu-util writes to 0x08000000. ST's factory option bytes make a
  programmed STM32G0B1 ignore the BOOT0 pin (RM0444 Table 17); whether the
  makers change them is not documented. On the EBB36/42 V1.1 the ROM boot
  loader drives the heater gate (PA2) high: disconnect 24 V first.
- RP2040 boards: as the Pico, through the `RPI-RP2` drive; the first time
  hold BOOT while connecting USB (or BOOT and RESET).

Tested (2026-12-14): all 16 firmwares build without warnings; ctest checks
the board tables, that the firmware's board pins match the app's, the
board recognition with shared USB IDs and the flash tools. Nothing is
**tested** on hardware.

## Getting started

### 1. Flash the firmware

**From the app** (ESP8266; ESP32 family, Raspberry Pi Pico, Arduino,
maker and toolhead boards experimental): build the program
first (step 2), pick the port in the sidebar and click **Flash firmware**.
OmniSpool closes the
connection, writes the firmware with esptool, connects again and checks that
the reader reports the new firmware version. After every connection OmniSpool
compares the reader's firmware with the one it ships for that microcontroller
(the reader's `mcu`). If
the shipped one is newer, the sidebar shows the update with an **Update
firmware** button; if the reader's protocol is too old for this program, a
dialog offers the update right away. Tested on Linux x86_64 with the NodeMCU
(2026-12-11): the notice for v14 → v15 showed, after flashing the reader
reported v15 and the notice was gone; the same for v15 → v16. The dialog
for an older protocol is covered by automated tests only, **not tested** on
hardware. If no firmware for the board is shipped, the log and a message
name the missing files, and you can choose a file. **Other file...** writes your
own `.bin` instead, e.g. from arduino-cli; its version is not checked. The
settings are those of the ESP8266 Arduino core upload for its D1 mini board, whose build OmniSpool uses for both boards:
921600 baud, reset via DTR/RTS, image at address 0x0; the rest of the flash
is not erased. For the ESP32 family they follow the arduino-esp32 upload
(921600 baud, reset via DTR/RTS, flash mode, frequency and size kept); the
image holds boot loader, partition table, `boot_app0` and program (the
core's merge step without padding) and is written at 0x0. Flashing an ESP32
chip from the app is **not tested**. If a board does not enter its boot
loader by itself (no auto-reset circuit, or DTR/RTS not passed on), the
flash question and the error message describe the BOOT and EN/RST buttons;
if the reader has not reported about 5 s after flashing, the app reminds
to press EN/RST. The build ships esptool and the firmware next to the program
(not for the Arduino UNO R4 and STM32 boards, see [Building](#building)). Tested on Linux x86_64 with the NodeMCU
(2026-12-10): firmware 14 flashed from the app, the reader then reported
v14; the same on 2026-12-11 with firmware 15 and 16 from the shared
ESP8266/ESP32 sketch. Windows and macOS **not tested**.

The Raspberry Pi Pico is flashed through its boot loader drive, without
esptool. If the selected port belongs to such a board (USB vendor ID
2E8A), the question names it, and OmniSpool sets the port to 1200 baud and
drops DTR, which restarts a running arduino-pico sketch into the boot loader
(`SerialUSB.cpp`); another device on the port is left alone. A drive that
was there before the restart belongs to another board and is not used;
several fitting drives are refused. OmniSpool waits up to 30 s for the
drive (`RPI-RP2` or `RP2350`, recognized by the
`Board-ID` in `INFO_UF2.TXT`), checks that every block of the UF2 file is
for that chip, copies the file and waits for the board's serial port. If no
drive appears (new board, other firmware), hold BOOTSEL while plugging the
board in; no port is needed then. On Linux the drive must be mounted;
OmniSpool does not mount it. **Other file...** takes a `.uf2` here. Covered
by automated tests with a folder in place of the drive; **not tested** on
hardware.

**With [arduino-cli](https://arduino.github.io/arduino-cli/)** (tested with
ESP8266 core 3.1.2):

```bash
arduino-cli core install esp8266:esp8266 --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli compile --fqbn esp8266:esp8266:d1_mini --libraries firmware/libraries --upload -p /dev/ttyUSB0 firmware/OmniSpool
```

For the ESP32 family (compiled with arduino-esp32 4.0.0), e.g. an ESP32-S3:

```bash
arduino-cli core install esp32:esp32 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli compile --fqbn esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default --libraries firmware/libraries --upload -p /dev/ttyACM0 firmware/OmniSpool
```

For the Raspberry Pi Pico (compiled with arduino-pico 6.5.0; Pico 2:
`rp2040:rp2040:rpipico2`), then hold BOOTSEL while plugging the board in
and copy `build-pico/OmniSpool.ino.uf2` to the drive that appears:

```bash
arduino-cli core install rp2040:rp2040 --additional-urls https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json
arduino-cli compile --fqbn rp2040:rp2040:rpipico --libraries firmware/libraries --output-dir build-pico firmware/OmniSpool
```

The FQBN of every chip is listed in `cmake/firmware.cmake`. The ESP32 core
copies its outputs into `firmware/OmniSpool/build/` (ignored by git); the
CMake build compiles a copy of the sketch in the build folder instead. The
ESP32 core downloads about 2.2 GB (sum of the Linux x86_64 sizes in its
package index) and took 7.1 GB on disk here, arduino-pico 1.5 GB.

On Windows use the COM port (e.g. `-p COM3`). In the Arduino IDE, install the
ESP8266 board package and both libraries, copy `firmware/libraries/OmniSpoolProtocol`
into your sketchbook's `libraries` folder, open
`firmware/OmniSpool/OmniSpool.ino` and upload with the board
"LOLIN(WEMOS) D1 R2 & mini", the "Dev Module" of your ESP32 chip (USB Mode
"Hardware CDC and JTAG" where the menu offers it) or "Raspberry Pi Pico" /
"Raspberry Pi Pico 2" of the arduino-pico package.

### 2. Build the program

See [Building](#building). There are no prebuilt binaries yet.

### 3. Connect

Pick the serial port in the sidebar and click **Connect**. About 1.5 s later
OmniSpool checks the reader with a ping and logs *Reader ready (device,
firmware version)*; if the reader announces itself first, the ping is
skipped. The sidebar switches to the chip the reader reports and logs the
change. Firmware before 32 is reported in the log with a request to flash
the current one; tag functions are refused until then. Buttons that
talk to the reader (read, write, analyse, clone, reset, ping, console) are
disabled while no reader is connected or another action runs. The status bar
shows the running action of every tab, with a progress bar where the
length is known (tag check, analysis, reset, MIFARE Classic writes,
flashing and long reader commands). Next to the name
it shows the current step of multi-step actions, e.g. the sector and key
being tried during an analysis or reset, or the esptool phase (connect,
erase, write, restart) while flashing. Name, step and progress bar stand
together at the right end of the status bar; a step too long for the
window is shortened, the full text is in its tooltip.

Linux: serial ports belong to the group `uucp` (Arch) or `dialout`
(Debian/Ubuntu). Either join that group or give the logged-in user access
with a udev rule, e.g. for the CH340 of the NodeMCU in
`/etc/udev/rules.d/70-omnispool-ch340.rules`:

```
SUBSYSTEM=="tty", ATTRS{idVendor}=="1a86", ATTRS{idProduct}=="7523", TAG+="uaccess"
```

## Using OmniSpool

**Every write starts with a check.** Before a tab writes, it runs the
read-only [tag analysis](#diagnostics) and checks whether its mode can
write this tag. If not, it sends no write command and logs the reason, the
result of the analysis and a hint to *Diagnostics → Tools → Reset tag*.
Errors during writing get the same hint. The hint is a link: a click starts
the reset of that tag (analysis, then the usual confirmation) and does
nothing if another tag is on the reader. If the analysis shows that no
reset is possible, the link opens the tag analysis instead. Firmware older
than 12 cannot check tags, so OmniSpool does not write with it. Tested
(firmware 14, 2026-12-10): on one tag the link started the reset, which
completed; on one MIFARE Classic 1K the check passed and the OpenSpool data
was written and read back. Other cases are not tested on hardware.

### Spoolman

Spoolman identifies a tag only by its UID; nothing is written onto the tag.
OmniSpool uses Spoolman's native tag links, which exist from Spoolman 0.27.0
on; with an older server it says so and links nothing.

- **Spoolman server**: `http://` or `https://` address, with a base path if
  Spoolman runs behind a reverse proxy (e.g. `https://example.org/spoolman`).
  **User name** and **password** are only for HTTP basic authentication, e.g.
  of a reverse proxy; Spoolman itself has none. The password is stored in the
  system keychain (or kept only until OmniSpool closes) and never shown.
  OmniSpool does not follow redirects, so the password is never sent to
  another address. Before the password goes to an `http://` address for the
  first time, OmniSpool warns that it travels unencrypted and sends nothing
  without confirmation (asked again after a restart or for another address).
- The spool list loads when the tab is opened and with **Refresh**. Archived
  spools are hidden unless **Show archived spools** is ticked.
- **Read tag UID** reads the UID of the tag on the reader.
- **Link tag to selected spool** links it. If the tag already belongs to
  another spool or filament, OmniSpool names it and asks whether to move the
  tag there.
- **Unlink tag** removes all tag links of the selected spool after asking;
  **Find spool by tag** selects the spool that has the tag. If no spool has
  it, OmniSpool looks for a filament the tag is linked to and names it.

State: tested 2026-12-12 with the reader against Spoolman 0.27.1 in a local
container (link, move after confirmation, declined move, unlink, find,
archived spool, tag of a filament) and against 0.26.1 (refused as too old);
the spool list also read from a second Spoolman 0.27.1 installation.
**Not tested**: a reverse proxy, HTTPS and HTTP basic authentication.

### OpenSpool

![OpenSpool tab](docs/screenshots/openspool.png)

1. Pick **brand**, Bambu filament **type** (e.g. `PETG`, `PA-CF`),
   **material** and **color** from SpoolmanDB or type them. OmniSpool fills
   in the color code and the **nozzle temperatures**; all fields can be
   changed. The color code can be typed as `FF8800` or `#ff8800`; a code
   typed into the color field moves to the color code field. Type and
   material are checked against each other, because readers choose the
   printer profile by the type:
   - Choosing one fills in the other if it is empty. The type comes from the
     words of the material name (`PA12-CF15` → `PA-CF`, `Silk PLA` → `PLA`,
     `PLA Aero` → `PLA-AERO`; none for unknown materials and blends such as
     `PC+ABS`). The material comes from the brand's SpoolmanDB list: same
     name, then a material of exactly this type, then one of the same base
     material; if none fits, the type name, with a hint.
   - If the other field holds another base material (e.g. `PETG` and
     `PLA`), a dialog offers to keep both or to set a fitting value. The
     same base material (e.g. `TPU-AMS` and `TPU-95A`) is accepted.

   Color and color code are checked against each other as well:
   - Choosing a color fills in its code if the code field is empty. If it
     holds another code, a dialog offers to keep both or to use the color's
     code.
   - Changing the code of a listed color asks for the name of a new color,
     suggesting the nearest
     [CSS color keyword](https://www.w3.org/TR/css-color-4/#named-colors)
     (e.g. `112233` → `midnightblue`). The question comes after a typing
     pause of one second, on Enter or when leaving the field. The new color
     is saved on this computer as an own color of the brand and material
     and appears below the SpoolmanDB colors. "Keep both" saves nothing.
     The trash button next to the color deletes the chosen own color; the
     form keeps its values.
   - Reading a tag keeps its color name and code; if the color list has
     another code for that name, the log says so.
2. The preview shows the exact JSON and its size, and which tag types it
   fits on.
3. Choose the **write protection** and click **Write tag**.

Written fields: `protocol` (`openspool`), `version` (`1.0`), `type`,
`color_hex` (6 digits, without `#`), `brand`, `min_temp`, `max_temp`, and,
if filled in, `color_name`, `material` (the SpoolmanDB material, e.g.
`TPU-95A`; Spoolman stores the same value in the filament field
`material`), `weight` (whole grams), `diameter` (mm) and `note`. Values are
written as strings, like the example in the OpenSpool specification. Known
readers ignore the extra fields; the Snapmaker U1 extended firmware and
OpenRFID also use `weight` and `diameter`. No known reader uses
`material`; OmniSpool fills in the material field from it when reading,
unless it does not fit the type (the form keeps the type and the log names
both). Temperatures come from
SpoolmanDB (a single value gives min = max); without data, a default for the
filament type is used.

An NTAG213 holds 144 bytes of NDEF data. The required fields alone already
need 148 bytes with the brand "Generic", so OpenSpool data usually needs an
NTAG215 (496 bytes) or NTAG216 (872 bytes). The OpenSpool project itself
lists only NTAG215/216 as supported.

**Read tag** fills the form from a tag. Tags with other content are
rejected.

After the check, OmniSpool identifies the tag and uses the NTAG or the
MIFARE Classic path. On **MIFARE Classic 1K/4K** it stores the same
NDEF message as described in NXP AN1304: a MIFARE Application Directory (MAD,
key A `A0A1A2A3A4A5`) and NDEF sectors (key A `D3F7D3F7D3F7`). A 1K holds an
NDEF message of up to 716 bytes, a 4K up to 3356 bytes. A blank tag (all
sectors with the transport key `FFFFFFFFFFFF`) is formatted first; a tag that
is already NDEF formatted is rewritten. Tags with other applications in the
MAD and tags with other keys are left alone. Of the known OpenSpool readers
only OpenSpool's ESPHome firmware reads MIFARE Classic tags, with a 7-byte
UID only from ESPHome 2026.10.0 on; OmniSpool warns about that. Tested on a
blank MIFARE Classic 1K with a 4-byte UID: formatting, writing, reading,
password protection and its removal. **Not tested**: 4K, 7-byte UIDs,
permanent lock, reading with ESPHome.

#### Write protection and passwords

| Choice | Effect on NTAG | Effect on MIFARE Classic | Reversible |
|--------|----------------|--------------------------|------------|
| None | Tag stays writable. Removes an existing password (the password is needed for that). | Key B `FFFFFFFFFFFF`, access bytes `7F 07 88` (as AN1304 and ESPHome) | – |
| Password | 4-byte NTAG password (`PWD_AUTH`). Reading stays open, writing needs the password. | The password's 4 bytes plus its 2-byte PACK become key B; access bytes `78 77 88` allow writing only with key B. Reading with key A stays open. | yes |
| Lock permanently | Sets the lock bits. The tag can never be written again. OmniSpool asks for confirmation. | Access bytes `07 8F 0F` (AN1304 read-only): no key can write again. Data and directory are written and checked first, then the sectors are locked; if locking stops half way, the tag stays readable. OmniSpool asks for confirmation. | **no** |

Passwords have a name and are generated randomly or entered as 12 hex
characters: 8 for the password, 4 for the PACK. MIFARE Classic needs all 12;
with only 8 entered the PACK is `0000`. Write down all digits of a password
you do not save. With **Remember**, a password is stored in the system keychain
(Secret Service/KWallet, Windows Credential Manager, macOS Keychain) and the
tag's UID is linked to it, so the next write to that tag picks it
automatically. Without it, the password is kept only until OmniSpool is
closed.

**Passwords → Export / Import** saves the remembered passwords to an
encrypted file (Argon2id key derivation, XChaCha20-Poly1305; passphrase of at
least 8 characters) and reads them back. Import only adds entries: if a name
already exists, the imported entry gets a suffix such as ` (2)`. There is no
plain-text export.

### Bambu Lab

![Bambu Lab tab](docs/screenshots/bambu.png)

Original Bambu Lab tags (FM11RF08S) use keys derived from the UID. The
derivation (HKDF-SHA256) is public
([Bambu Research Group RFID Tag Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide))
and implemented in the app, so the
RC522 can read original tags. The app reads them with one
`mfcread` per sector and the keys it derives; tested on the NodeMCU
(2026-12-12) with a clone on a Gen 2/CUID card (16 of 16 sectors), with an
original tag **not tested**.
Tested with the firmware command `bamburead` on one original tag (PETG HF):
all 64 blocks read. Tested in the Bambu tab with one original tag: read,
dump saved to the dump database and still there after a restart (with the
earlier storage next to the program; the user data folder is **not tested**
with a real tag). Writing
a clone onto a magic card is **not tested**.

- **Read Bambu tag** reads all 64 blocks, shows material, name and color
  (with a color box, as in the filament/color list) and saves the dump to
  `bambu_dumps/<UID>.json` in the user's data folder, with its own
  `index.json` (Qt `AppDataLocation`; on Linux
  `~/.local/share/OmniSpool/OmniSpool/`). Builds and database updates
  replace only the collection next to the program, never own dumps. Own
  dumps that older versions saved next to the program are copied there on
  start; the old files stay. The dump list shows both. Own dumps
  join the collection's entry with the same variant ID (block 1), else the
  one with the same name and color; without a match the entry is named
  after the color code (e.g. *PETG HF / #000000FF*). A tag never returns
  key A, so it reads as `00`; OmniSpool derives it from the UID like the
  firmware and stores it, as in the collection dumps. Without it a clone
  of an own scan would carry key A `000000000000`. Dumps loaded with a
  zero key A (older own scans, 2 incomplete collection dumps) are
  completed the same way. Checked against all 9536 collection dumps.
  A stored dump with the same UID (collection or earlier scan) is never
  overwritten: with the same content OmniSpool uses the stored dump, which
  also holds the unreadable key B; otherwise the log warns.
- **Write clone to magic card** takes one random dump of the selected
  filament/color (e.g. one of 446 for *PLA Basic / Black*) and writes it
  completely, including UID and keys, onto a magic card. After the check,
  OmniSpool detects the card and picks the way to write it:

  | Card | How OmniSpool writes it |
  |------|-------------------------|
  | Gen 4 GTU | Backdoor write (`CF … CD`) with the default password, then reads the clone back with the Bambu keys. |
  | UFUID / USCUID | Gen 1 backdoor write, reads the clone back, then seals the card (asks first; sealing is permanent) and checks that it no longer answers magic commands. The AMS ignores unsealed cards. |
  | FUID | Normal write including block 0; asks first, because the UID can be written only once. |
  | Gen 2 / CUID | Normal write including block 0; warns first that the AMS can make these cards unusable (issue #41). |
  | Gen 1a/1b | Refused: the AMS rejects cards that answer command 0x40. |
  | Gen 3, GDM | Not implemented. |

  FUID and Gen 2/CUID clones are written with
  `mfcwrite`: block 0 alone (the firmware checks its BCC first; a wrong one
  makes Gen 2 cards undetectable), then blocks 1–63; the firmware reads
  every block back, then OmniSpool reads the clone with the Bambu keys.
  Tested in an emulator (2026-12-11: firmware 17 for the RP2040 in
  rp2040js with an emulated RC522 and Gen 2 card): the card holds the same
  bytes as after a `bambuwrite` clone with firmware 16. Tested on the NodeMCU
  with firmware 17 (2026-12-11) on one Gen 2/CUID card: UID 7D40AA41 became
  0A0386AC, the clone read back like the dump, and the AMS check warned that
  block 0 accepts writes with key A. FUID cards **not tested**. The app
  writes sector by sector, because a line holds at most 300 characters.
  Tested in the emulator (firmware 19,
  2026-12-11): the card holds the same bytes as after `bambuwrite` with
  firmware 16. Tested on the NodeMCU with firmware 19 (2026-12-12) on one
  Gen 2/CUID card: written, read back like the dump, AMS check warned.

  The check before writing refuses Gen 2/CUID and FUID cards that are not
  blank (keys `FFFFFFFFFFFF`, access bits `FF0780` in every sector): the
  firmware writes block 0 first and would leave a half-written card. The
  cloning guide in queengooborg's fork of the RFID Tag Guide
  ([docs/WriteTags.md](https://github.com/queengooborg/Bambu-Lab-RFID-Tag-Guide/blob/ea8c0b86669a6b8b7bc0dded7e39db94e91e8ea5/docs/WriteTags.md))
  reports Gen 4, FUID and UFUID as working with the AMS; that is their
  report, and OmniSpool's UFUID sealing follows it. Tested by us on one new
  Gen 2/CUID card (firmware 14, 2026-12-10): the clone reads back like the
  dump (all data blocks, key A, access bits; key B is not readable). Other
  magic cards **not tested**.
- **Check AMS safety** (also run after every successful clone)
  tests whether block 0 of the card on the reader accepts writes with key A
  or key B of the loaded dump. The firmware sends only the first half of the
  write command and switches the field off, so nothing is written. A card
  that accepts writes gets a warning: the AMS overwrites block 0 of such
  cards (issue #41). Errors and unreadable answers never count as safe.
  Tested on that CUID card after cloning: block 0 accepted writes with key
  A, the warning was shown, and block 0 was unchanged afterwards. The result
  "refuses writes" is **not tested** on hardware. Such a card can be reused
  after *Diagnostics → Tools → Reset tag*.

**Original tags and finished clones cannot be written.** Their sector
trailers carry the access bytes `87 87 87` ("read with key A/B, write
never"). Custom data would also fail the AMS's RSA signature check; only
genuine dumps stay valid.

### Diagnostics

![Diagnostics tab](docs/screenshots/diagnostics.png)

- **Tag info and magic card detection** shows chip, UID,
  ATQA, SAK, ATS and GET_VERSION, the magic card features found (Gen 1a/1b,
  USCUID/UFUID, Gen 2/CUID, FUID, Gen 3, Gen 4 GTU, GDM, magic NTAG) and
  which OmniSpool modes fit the tag, with the reason when one does not. The
  probes follow Proxmark3 and never send write data; see
  [firmware/PROTOCOL.md](firmware/PROTOCOL.md#select). Tested on a plain
  MIFARE Classic 1K (identified as such, no magic card features found);
  **not tested** on magic cards or NTAG.
- **Sector scan** shows for every MIFARE Classic sector which key works and
  whether it can be read and written. To test writing it writes the first
  block of each sector back unchanged; the tag is checked before. A factory-new tag shows key
  `FFFFFFFFFFFF` (A), read and write for all sectors. Tested on a blank
  MIFARE Classic 1K. Firmware 18 tries every key of its list as key A and
  key B and selects the card again after each wrong one; firmware 17 and
  older found only `FFFFFFFFFFFF`, because after a wrong key the card must
  be selected again (seen on a Gen 2 card, 2026-12-10). Tested on the
  NodeMCU (2026-12-11) with an NDEF-formatted Gen 2 card: firmware 17 opened
  no sector (71 s), firmware 18 all 15 with key B `FFFFFFFFFFFF` (0.8 s).
  With keys that are not in the list it tries the whole list in every
  sector: on a Bambu clone (keys derived from the UID) firmware 19 found no
  key in 78.9 s (2026-12-12). It therefore first tries the keys
  the app derives from the UID. Tested on the NodeMCU (2026-12-12): on a
  Bambu clone all 15 sectors in 0.7 s (without the keys 77.2 s, none); on
  a blank card 1.62 s instead of 0.70 s, because the wrong keys are tried
  first; in the Diagnostics tab all 15 sectors of a second clone.
- **NTAG details** shows type, UID, capability container, lock bytes,
  password configuration (AUTH0, ACCESS), the NDEF records and a hex dump.
- **Analyse tag** reads the
  tag with the keys OmniSpool knows and writes nothing. A summary comes
  first: chip and magic card features, content (empty, OpenSpool, other
  NDEF, Bambu Lab, partly reset), how many sectors open, whether block 0
  is writable (MIFARE Classic) or type, protection and capability container
  (NTAG), and whether a reset is possible, with what it writes and what
  stays or why not. Below, a table lists the MIFARE Classic sectors with
  the key A and key B that open them; sectors with the same keys and access
  bits share one row, and each access bits value is explained once in plain
  text (NXP MF1S50YYX_V1 Tables 7 and 8). The view jumps to the summary.
  Known keys: transport `FFFFFFFFFFFF`, MAD `A0A1A2A3A4A5` and NDEF
  `D3F7D3F7D3F7` (NXP AN1304), the Bambu keys of the UID, the keys of a
  stored Bambu dump, `000000000000` and the OmniSpool password linked to
  the UID. Tested (firmware 14, 2026-12-10) on one Gen 2/CUID card with
  OpenSpool data.
- **Tools → NFC-V tags**, only shown with a reader chip that supports
  ISO 15693: reads the memory with the lock status of every block and
  writes one block. Before writing it checks the tag, shows the old and the
  new bytes and asks; locked blocks and the counter of an ICODE SLIX2
  (block 79) are refused. The block is read back. OmniSpool never sends lock
  or password commands. **Not tested** on hardware.
- **Tools → Reset tag** runs the same analysis, shows the plan, asks for
  confirmation and then uses the procedure for the tag on the reader:
  - MIFARE Classic with known keys (plain cards, Gen 2/CUID, FUID, sealed
    UFUID, OpenSpool cards with or without password): every sector gets
    keys `FFFFFFFFFFFF`, access bits `FF0780`, data `00`. Where the access
    bits only let key B change them (Bambu `87 87 87`, AN1304), key B is
    used. Each sector trailer is written as few times as possible (none if
    it is already in transport state, once where key B may change keys and
    access bits), because a tag taken away while a trailer is written can
    lose that sector for good (2026-12-12: a field cut 2250–3500 µs into the
    write left a trailer of zeros on Gen 2/CUID cards). If writing fails,
    the reset checks whether the tag is still on the reader and says so.
    Sectors locked for good (e.g. OpenSpool's permanent lock), an
    unknown key A or a needed but unknown key B prevent the reset. A tag
    never returns key B; for Bambu tags it comes from a stored dump, so an
    original that is not in the collection cannot be reset. Originals and
    sealed clones (Bambu content, block 0 not writable) need a ticked "I
    know what I am doing".
  - Gen 1a and unsealed UFUID: blocks 1 to the end through the backdoor
    commands 40/43, no key needed; Gen 4 GTU: through the CF commands with
    the default password `00000000`. Same content as Proxmark3 `hf mf
    cwipe` and the Gen 4 wipe script; block 0 stays.
  - Gen 2/CUID card whose block 0 claims another type (SAK and ATQA of
    block 0 not MIFARE Classic; many of these cards answer with them):
    the analysis still reaches it (`anytype`), and the
    reset writes SAK `08` and ATQA `0004` (MIFARE Classic 1K) back,
    keeping UID and manufacturer bytes; then the sectors are reset with a
    second run. A 4K card gets the 1K values too. The firmware refuses to
    write such a block 0 in the first place. Tested (firmware 21,
    2026-12-12) on one Gen 2/CUID card set to SAK `00`, ATQA `0044`.
  - NTAG213/215/216: user memory gets the delivery content of the NXP data
    sheet (Rev. 3.2, 8.5.6 Tables 5–7: an empty NDEF message, on the NTAG213
    after a Lock Control TLV), the rest `00`; PWD `FFFFFFFF`, PACK `0000`,
    AUTH0 `FF` (Table 11). Needs the stored password if the tag is
    protected. Lock bits, a read-only capability container and CFGLCK can
    never be undone (8.5.2–8.5.4) and prevent or limit the reset.

  The UID, block 0 and one-time programmable parts always stay. A stopped
  MIFARE Classic reset continues when started again. Whenever a tag cannot
  be written, the OpenSpool and Bambu Lab tabs point to this tool in the
  log. The MIFARE Classic write steps reset one Gen 2/CUID Bambu clone on
  hardware (firmware 14, 2026-12-10, before the analysis was added); with
  firmware 21 (2026-12-12) the reset of one Gen 2/CUID card after an
  OpenSpool write and after three writes cut off by killing the CLI was
  tested. The message for a tag removed during a reset and the other
  procedures are **not tested** on hardware.
- **Tools → Clone tag** copies one tag onto another without showing an
  analysis. *Read source* keeps the tag in memory, *Write to target* checks
  the tag on the reader, asks once, writes and compares; several targets in
  a row are possible. Both tags must be of the same kind:
  - MIFARE Classic: data, keys and access bits of every sector. The UID
    comes along on magic 1K tags (Gen 2/CUID, FUID, UFUID, Gen 4 GTU,
    Gen 1a), if the source has a 4-byte UID; any other tag keeps its own.
  - NTAG213/215/216: the user memory, also onto another size if it fits.
  - NFC-V: all blocks onto a tag with the same block size and at least as
    many blocks; the counter of an ICODE SLIX2 stays.

  The source must open with the keys OmniSpool knows (see *Analyse tag*);
  there is no partial clone and no key search. An unknown key B is
  reported and written as `000000000000`. Locks and NTAG passwords are not
  copied, so the clone stays writable; a UFUID tag is not sealed. A target
  that holds data is overwritten after the question; if a sector or block
  cannot be written, nothing is. Only what differs is written, and sector 0
  with the UID last, so a stopped clone continues when it is repeated.
  Tested on the NodeMCU (2026-12-16) with one Gen 2/CUID tag as source and,
  blanked and with another UID, as target: OpenSpool and Bambu data with
  the UID, also stopped and continued. **Not tested** on hardware: two
  separate tags, other magic tags, NTAG, NFC-V.
- **Device** pings the reader or derives the Bambu keys for a UID;
  **Raw console** sends protocol lines by hand
  ([firmware/PROTOCOL.md](firmware/PROTOCOL.md)).

## Command line

`omnispool-cli` runs the flows of the app without the window, e.g.
for scripts or another front end. It shares the core, settings and data
with the app and prints text or, with `--json`, one JSON object:

```bash
omnispool-cli ports
omnispool-cli --port /dev/ttyUSB0 tag info
omnispool-cli --port /dev/ttyUSB0 --json openspool read
```

Commands, JSON keys, exit codes and the compatibility rule:
[docs/CLI.md](docs/CLI.md). It also writes OpenSpool data, resets tags,
clones Bambu dumps, links tags in Spoolman, checks and flashes the firmware,
manages the saved passwords and sends raw commands, with the same checks
and the same questions as the app (answered with `--confirm <id>` in
scripts).

## Building

Requirements: CMake 3.16 or newer and Qt 6.7 or newer (Core, Gui, Widgets,
Network, SerialPort, LinguistTools, Test).

On Windows the compiler can be the MinGW that Qt ships; only CMake and the
compiler have to be in `PATH`.

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt install path>
cmake --build build
ctest --test-dir build --output-on-failure
```

Nothing else has to be installed. CMake takes the two optional libraries from
the system or downloads them (SHA-256 checked) and prints which ones it uses;
if a download fails, it builds without them:

| Library | For | Without it |
|---------|-----|------------|
| [QtKeychain](https://github.com/frankosterfeld/qtkeychain) (Qt 6 build, `Qt6Keychain`) | remembering NTAG passwords in the system keychain | passwords only until OmniSpool is closed |
| [libsodium](https://libsodium.org) 1.0.13 or newer | encrypted export/import of the passwords | export/import disabled |

QtKeychain 0.18.0 is built from source; on Linux this needs Qt D-Bus and
libsecret. libsodium 1.0.22 is the release DLL for 64-bit MinGW and is built
from source on Linux and macOS (needs `make`); with MSVC, install it
yourself. Packages: Arch `qtkeychain-qt6 libsodium`, Debian/Ubuntu
`qtkeychain-qt6-dev libsodium-dev`, Homebrew `qtkeychain libsodium`.

| Option | Default | What it does |
|--------|---------|--------------|
| `OMNISPOOL_WITH_KEYCHAIN`, `OMNISPOOL_WITH_SODIUM` | `ON` | `OFF` builds without QtKeychain or libsodium. |
| `OMNISPOOL_FETCH_LIBRARIES` | `ON` | `OFF` uses only installed libraries. |
| `OMNISPOOL_FETCH_ESPTOOL` | `ON` | Downloads the [esptool](https://github.com/espressif/esptool) 5.7.0 release binary for the target platform (archive 62–79 MB), checks its SHA-256 and copies `esptool` and its license to `esptool/` (17 MB on Linux x86_64). Release binaries exist for Linux x86_64/arm64/armv7, macOS x86_64/arm64 and Windows x86_64. Without one, or if the download fails, the program uses `esptool` from `PATH` (version 5 or newer). |
| `OMNISPOOL_FETCH_ARDUINO_TOOLS` | `ON` | Downloads avrdude 8.3, dfu-util 0.11-arduino6 and bossac 1.9.1-arduino7 release binaries, checks their SHA-256, adds their licenses and copies them to `avrdude/`, `dfu-util/` and `bossac/`. Without a binary for the platform (avrdude: no macOS arm64), the program uses the tool from `PATH`. |
| `OMNISPOOL_BUILD_FIRMWARE` | `OFF` | `OFF` takes the reader firmware from `firmware/images`. `ON` builds it with `arduino-cli` for every installed core (list: `cmake/firmware.cmake`); the other boards keep the image from `firmware/images`. |

`firmware/images` holds the reader firmware of 33 boards as `OmniSpool-<id>`
(`.bin`, for RP2040/RP2350 `.uf2`, for AVR and nRF52 `.hex`, plus `.json` with
firmware and protocol version). **Not included**, because the licenses of
their USB or chip libraries do not allow it
([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md#reader-firmware-images)):
Arduino UNO R4 and all STM32 boards. Their firmware needs `arduino-cli`, the
Arduino core and `-DOMNISPOOL_BUILD_FIRMWARE=ON`; otherwise the app names the
missing files. A failed firmware build only warns (arduino-esp32 3.2.1 does
not know the ESP32-C5 and -S31).

The build copies `data/` and the firmware next to the program on every build
(tested with Ninja, Unix Makefiles and Ninja Multi-Config) and creates
`omnispool-cli` next to it; that one links no Qt Widgets. On Windows it also
runs `windeployqt`, so the programs start without Qt in `PATH`.

Platforms: OmniSpool targets Windows, Linux and macOS, including ARM. This
version was built and tested on Linux x86_64 (Qt 6.12.1, GCC 16), also with
both libraries downloaded. Windows (2026-12-16): built in a Windows 11 virtual
machine with Qt 6.8.3 (MinGW 13.1), CMake 4.5.1 and all default options; all
tests pass (`tst_sources` needs Python and was left out), the keychain test
against the Windows Credential Manager too. On a
Windows PC, connecting to a Raspberry Pi Pico works (2026-12-16) and, with an
earlier build, reading an original tag in the Bambu tab; everything else with
a reader is **not tested** there. MSVC, macOS and ARM: **not tested** with
this version.

## Tests

`ctest` runs all Qt Test programs. They never touch the system keychain
(`OMNISPOOL_NO_KEYCHAIN=1`; the program honors it too), a real reader or a
real server. `tst_mainwindow` points the program at a temporary dump folder,
scan folder and filament database (`OMNISPOOL_BAMBU_DUMPS_DIR`,
`OMNISPOOL_BAMBU_SCANS_DIR`, `OMNISPOOL_FILAMENT_DB`; the program honors
them too), so the copies next to the program and own scans stay
untouched; ctest sets `OMNISPOOL_BAMBU_SCANS_DIR` for every test. Flashing runs `fake_esptool` instead of esptool
(`OMNISPOOL_ESPTOOL`, `OMNISPOOL_FIRMWARE_DIR`; the program honors them too)
and never opens a real port; only `shippedToolsAcceptArguments` starts the
shipped tools, with a port that does not exist. UF2 files go to a folder in place of the boot loader
drive (`OMNISPOOL_UF2_DRIVES`, honored by the program too). The reader is simulated; `tst_mfc` includes a MIFARE Classic
model that applies the access conditions of the data sheet, and
`tst_spoolman` a Spoolman server; `tst_i15` and `tst_type5` use models of
NFC-V tags. `tst_cli` runs every command of
`omnispool-cli` against a simulated reader and checks that the promised
commands, options and JSON keys are still there. Two programs run only on request:

```bash
OMNISPOOL_TEST_KEYCHAIN=1 build/tests/tst_keychain
OMNISPOOL_TEST_PORT=/dev/ttyUSB0 build/tests/tst_hardware
```

- `tst_keychain` stores, reads and deletes a test entry in the real system
  keychain.
- `tst_hardware` needs the shipped firmware. It checks the protocol
  (capabilities, `id` echo, options, error codes) with any tag or none. It
  also checks the argument checks of `mfcread`, `mfcwrite` (also with
  `block0`), `mfcwprobe`, `raw`, `field`, `i15inv` and `i15xfer`, the
  reader setting (`cfgget`, `cfgset`, wrong pins and back), switches the
  field and
  identifies the tag on the reader twice with `select` (nothing is
  written). The NTAG tests need a free NTAG215/216 on the reader for about
  a minute. They write OpenSpool data,
  set and remove the password `11223344` and restore the original content;
  they never lock the tag. They skip locked, password-protected, NTAG213 and
  non-NTAG tags. The MIFARE Classic test needs a blank 1K/4K or one written
  by OmniSpool. It writes OpenSpool data, sets and removes key B
  `11223344AABB` and never locks the tag; the tag stays NDEF formatted with
  key B `FFFFFFFFFFFF`.

The screenshots in this README are rendered by `tst_screenshots`. After UI
changes, update them with:

```bash
cmake --build build --target update_screenshots
```

## Data sources

`data/sources.json` pins every external source to a commit.
`tools/update_sources.py` downloads that commit (only `.json` files, cached
in `.cache/`) and runs the matching parser in `tools/parsers/`, which writes
the compact data into `data/`. Python 3.12 or newer, no extra packages.

```bash
python tools/update_sources.py               # regenerate data/ from the pinned commits
python tools/update_sources.py --bump        # move all sources to their newest commit first
python tools/update_sources.py --only bambu  # one source only
python tests/tst_sources.py                  # test the parsers
```

| Source | Data | License |
|--------|------|---------|
| [SpoolmanDB](https://github.com/Donkie/SpoolmanDB) | `data/filament_db.json` | MIT |
| [Bambu-Lab-RFID-Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library) | `data/bambu_dumps/` | GPL-3.0 |

The OpenSpool tab can also load the newest SpoolmanDB directly from the web
(*Load SpoolmanDB from the web*); that is independent of `data/sources.json`.

## Project layout

```
OmniSpool/
├── CMakeLists.txt              Qt project, version number (project VERSION)
├── cmake/                      downloads (flashing tools, libraries), firmware build
├── src/
│   ├── main.cpp                Application setup, translator
│   ├── mainwindow.*            Sidebar, tabs, log, menus
│   ├── cli/                    omnispool-cli (docs/CLI.md)
│   ├── core/                   No widgets; shared by app and CLI
│   │   ├── readerconnection.*  Line-based JSON protocol, any QIODevice
│   │   ├── readeraction.*      One reader command, exactly one result
│   │   ├── frontend.h          Questions and hints from flows to GUI or CLI
│   │   ├── writegate.*, writecheck.*  Check before every write
│   │   ├── openspoolread.*, bamburead.*  Reading flows
│   │   ├── tagreport.*         Text and JSON output of tag data
│   │   ├── protocol.h          Access to the shared protocol constants
│   │   ├── ndef.*, ntag.*      NDEF messages, NTAG memory layout
│   │   ├── mfc.*, mfcndefjob.* MIFARE Classic access bits, MAD, NDEF
│   │   ├── mfcresetjob.*       MIFARE Classic reset to transport state
│   │   ├── type5.*, type5write.*  NFC-V tags: memory, writing a block
│   │   ├── tagkeys.*, taganalysis.*, taganalyzer.*  Tag analysis
│   │   ├── tagreset.*          Reset plan and procedure per tag family
│   │   ├── tagclone.*, tagcloneflow.*  Cloning a tag: plan, then read, write, compare
│   │   ├── tagidentity.*       Tag identification, fitting modes
│   │   ├── commandsequence.*, magicclone.*  Magic card clone steps
│   │   ├── spoolmanclient.*    Spoolman REST API
│   │   ├── openspool.*         OpenSpool format
│   │   ├── passwordstore.*     NTAG passwords, UID mapping, export/import
│   │   ├── secretbackend.*     System keychain (QtKeychain) or memory
│   │   ├── exportcrypto.*      Encryption of the export (libsodium)
│   │   ├── filamentdb.*        Filament database (SpoolmanDB)
│   │   ├── bambudumpstore.*    Bambu dump folder and index
│   │   ├── hardware.*          Microcontrollers, readers, pins
│   │   ├── firmwareflasher.*   "Flash firmware": esptool, avrdude, dfu-util, bossac, UF2
│   │   └── language.*          Language setting
│   └── ui/                     One class per sidebar, tab and dialog
├── translations/               OmniSpool_de.ts (+ _en.ts for plurals)
├── tests/                      Qt Test programs (ctest), screenshots
├── docs/CLI.md                 Command line (binding interface)
├── docs/screenshots/           Rendered by tst_screenshots
├── docs/research/              Research notes for design decisions (with sources)
├── firmware/
│   ├── PROTOCOL.md             Serial JSON protocol (binding)
│   ├── README.md               Adding a reader platform
│   ├── libraries/OmniSpoolProtocol/  Shared protocol constants
│   ├── images/                 Built firmware per board, licenses/ of its parts
│   └── OmniSpool/              Firmware for 32-bit boards (one sketch)
├── data/                       filament_db.json, bambu_dumps/, sources.json
└── tools/                      update_sources.py, parsers/
```

## Contributing

Contributions are welcome. Please read [CONTRIBUTING.md](CONTRIBUTING.md)
first; AI coding agents additionally follow [AGENTS.md](AGENTS.md).

## License

OmniSpool is licensed under the GNU Affero General Public License v3.0 or
later (AGPL-3.0-or-later), see [LICENSE](LICENSE). Third-party components and
data keep their own licenses, see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
