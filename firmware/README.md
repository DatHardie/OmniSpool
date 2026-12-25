# Reader firmware: platform support

OmniSpool talks to every RFID reader over the same JSON
protocol ([PROTOCOL.md](PROTOCOL.md)). The Qt app is **platform-independent**
— it only knows COM ports, TCP and JSON. One sketch serves every board:

```
firmware/
├── PROTOCOL.md                          Protocol specification (binding)
├── libraries/OmniSpoolProtocol/         Shared constants (SP_CMD_/SP_ST_/SP_KEY_)
│   └── src/OmniSpoolProtocol.h
├── libraries/OmniSpoolReaders/          Reader chip drivers, SPI and I2C buses
│   └── src/
├── libraries/OmniSpoolCore/             Qt-free core (plain C++17), used by the app and screens
│   └── src/
├── libraries/OmniSpoolDevice/           display, touch and screens (ESP32, LVGL)
│   └── src/
├── libraries/OmniSpoolUpdate/           firmware updates and Wi-Fi (ESP32, ESP8266)
│   └── src/
└── OmniSpool/                           the firmware
    └── OmniSpool.ino                    ESP8266, ESP32 family, RP2040, RP2350, Arduino,
                                         SAMD21, SAMD51, nRF52840, SAM3X8E, STM32F4,
                                         toolhead boards (STM32G0B1/G431/H723, RP2040),
                                         LCDWIKI ES3C40P (ESP32-S3 with display)
```

One line buffer of 301 bytes per serial port holds the request and then the tag data of the reply
(ESP32 4237, ESP8266 2189 bytes: blocks of `fwupdate`). `libraries/OmniSpoolUpdate` writes a new
firmware with the `Update` class of the core and keeps it only once it works. It also holds the TCP server
([protocol](PROTOCOL.md#in-the-network)): one more input of the sketch, with the same buffer size.
Protocol names and tables are in flash (`PROGMEM`, `SP_PROGMEM`).

## Reader drivers

`libraries/OmniSpoolReaders` also builds on the PC for the tests. At boot the firmware tries the
board's SPI pins, then I²C (boards with a shared I²C bus the other way round): first a CLRC663
(identified by reading only), then an MFRC522, a PN532 and an
ST25R3916. A PN5180, PN7150 or PN7160 is used only when `cfgset` names it. 8-bit AVR boards have
the MFRC522 over SPI and no `cfgset` (flash full). Tested on hardware with a
MIFARE Classic tag and NTAG clones: the MFRC522 over SPI, the PN532 over I²C and the CLRC663 over SPI
([test status](../docs/test-status.md)).

| Driver | After | Details taken from other projects (no code copied unless noted) |
|---|---|---|
| `OsrMfrc522` | NXP MFRC522 Rev. 3.9 | |
| `OsrPn532` | NXP UM0701-02 | |
| `OsrClrc663` (also MFRC630, MFRC631) | NXP CLRC663 Rev. 5.4 | NXP NFC Reader Library v05.19.00, `phhalHw_Rc663_Int.c`: no ISO 15693 on MFRC630/631, TxClkMode 001 is ASK 100 %. Measured on a CLRC66301/02 at 3.3 V: with TxAmp, DrvCon and RxThreshold of Tables 278 and 288 noise broke every MIFARE Classic login; carrier 1000 mV below TVDD, CwMax off and MinLevel C: 400 of 400 logins, 187 of 188 answers to a write (MinLevel 8: 389 and 42 of 47; a tag disturbs the receiver while it saves). ISO 15693, measured with an ICODE SLIX2: transmitter of Table 288, gain 51 dB, MinLevel C; collision detection off, because it reported collisions for a single tag. On the ES3C40P, with 3.3 V and GND from another board, the field garbles SPI: of 174000 register accesses 59 at 4 MHz, 0 at 6.7 MHz, 1 at 8 MHz, 357 at 10 MHz; with Table 278 1686, 8, 8 and 5914; none with the field off. The values above were measured at 4 MHz. The driver reads its settings back before every command |
| `OsrPn5180` | NXP PN5180 Rev. 4.3 | |
| `OsrPn71xx` (PN7150, PN7160, PN7161) | NXP UM10936 Rev. 1.8, UM11495 Rev. 1.8, NCI 1.0 | Electronic Cats PN7150 library 3.1.1 and Happy-Hare: CORE_INIT_CMD `20 01 02 00 00` (`Electroniccats_PN7150.cpp:222`, `pn7160_driver.py:33`), offsets in RF_INTF_ACTIVATED_NTF (`Electroniccats_PN7150.cpp:1308-1317`, `pn7160_driver.py:1305-1345`), status 0x14 after a 4-bit ACK (`ISO14443-3A_write_block.ino:50`). Linux `include/net/nfc/nci.h`: NCI 2.0 values for ISO 15693 |
| `OsrSt25r3916` (also ST25R3916B) | ST DS12484 Rev. 8, DS13541 Rev. 11 | M5Unit-NFC 0.2.0, `unit_ST25R3916_nfca.cpp`: received parity (`:616`, `:761-762`) |
| `OsrCrypto1` (cipher for the ST25R3916) | | code adapted from M5Unit-NFC 0.2.0 and M5Utility 0.3.1 (MIT) |
| `OsrI15` (ISO 15693 for all chips) | ST DS13519 Rev. 9, NXP SL2S2602 Rev. 4.1 | |

`OsrFrameReader` holds selection of a tag, halt and CRC for the chips that only exchange frames:
MFRC522, CLRC663 and PN5180.

Rules for the drivers: identify the chip by reading before anything is written, and never write a
chip's EEPROM or stored configuration. When several tags answer, `wakeup()` selects none and `several()`
tells how sure that is: a write must never go to a tag nobody chose. RC522 compatibles (chip version 82) report no
collision; their answer ends within the UID.

To check on real modules:

- PN5180, ST25R3916: short frames and frames without CRC. Until then they announce no
  `raw`, which keeps the magic card functions off. The PN71xx add parity and CRC themselves and
  can never do this.
- CLRC663: two NFC-V tags at once, an NFC-V tag beside an NTAG.
- PN71xx: reading with the option bit (without the lock status the app writes no block), colliding
  answers, two tags at once.
- ST25R3916: waiting without the IRQ line, collisions, 4-bit answers, supply measurement at 3.3 V.

## Adding a new platform (checklist)

1. **Pin block**: every board gets an `#elif` block in
   `OmniSpool/OmniSpool.ino` (`SS_PIN`, `RST_PIN`, `UART_PORT`) and its name
   in `mcuName()`.
2. **Platform notes**:
   - ESP32 family: pins and serial ports per chip are set with `#if` at the top of the sketch. A new
     chip needs its `ESP_RESERVED` list, the same pins as `chipPins()` in
     `src/core/hardware.cpp` (`tst_firmwareflasher` compares them).
   - RP2040/RP2350 (Pico): arduino-pico core; `Serial` is the board's USB port and sends only
     with DTR unless `ignoreFlowControl()` is set.
   - Arduino with 8-bit AVR: the flash of the Leonardo is full (24 bytes left with firmware 41);
     build it after every change of the sketch, `OsrMfrc522` or `OsrFrameReader`.
   - Maker boards: one image per board, pins per board macro (`ADAFRUIT_FEATHER_M0_EXPRESS`,
     `SEEED_XIAO_M0`, `ARDUINO_BLACKPILL_F411CE` …). `Serial` is the USB
     port and sends only with DTR; the Due listens on the Programming Port
     (`Serial`) and the native port (`SerialUSB`). Black Pill pins are core
     indices (A4 = 4), since `PA0`–`PB1` are 192 and up.
   - Toolhead boards: one image per board from the core's generic chip entry; `cmake/firmware.cmake` adds
     the board define as `FQBN+OMNISPOOL_BOARD_<name>`
     (`compiler.cpp.extra_flags`). The board block sets `SS_PIN`,
     `RST_PIN`, `OMNI_SCK`/`OMNI_MISO`/`OMNI_MOSI` (SPI moved to the
     connector), `OMNI_SDA`/`OMNI_SCL`, `OMNI_HOLD` (driven high: CS of
     other chips, the H36 V2.0 USB switch), `OMNI_LOW` (driven low: heater
     gate) and `OMNI_NO_SPI` (I²C only). STM32 pins are `digitalPin[]`
     indices of the core variant. `tst_firmwareflasher` checks the blocks
     against `makerBoards()`. arduino-pico's `mksthr36`/`mksthr42` entries have wrong I²C pins and
     flash size, so the MKS boards use `generic` too.
   - Board images (LCDWIKI ES3C40P): the board block sets `OMNI_BOARD` (the image ID, sent as
     `board`), `FW_VERSION_<ID>` (own version count, above `FW_VERSION`; read by
     `build_firmware.cmake`, `firmware.cmake` and `tst_firmwareflasher`) and `OMNI_FW_VERSION`.
     `OMNI_SHARED_WIRE`: Wire starts once in `setup()` on `OMNI_SDA`/`OMNI_SCL` and is never
     ended, because touch and codec share it; `cfgset` accepts only these pins. The reader's SPI is
     SPI3 on `OMNI_SCK`/`OMNI_MISO`/`OMNI_MOSI`, started only while a reader is searched or used
     there; the display has SPI2. `OMNI_PINS`
     limits RST/IRQ to the free header pins, `OMNI_I2C_TAKEN` keeps reader addresses off the
     board's own I²C chips. `OMNI_DISPLAY` starts `libraries/OmniSpoolDevice`: LVGL in its own
     task on core 0, touch as an own device on Wire's I²C bus; its `extras/lv_conf.h` goes next
     to LVGL, which `cmake/firmware.cmake` downloads for the boards in `_fw_display_ids`, together
     with the font Noto Sans (built as library `OmniSpoolFont`, drawn by LVGL's TinyTTF). Screen
     texts are `OSC_TR` like in OmniSpoolCore; `src/i18n/OsdTextsDe.cpp` is generated from
     `translations/OmniSpool_de.ts` ([after a change](../docs/development.md#after-a-change)), and
     the language is kept in the NVS key `lang`. The filament list `src/data/OsdFilamentData.cpp` and
     the field tables `OsdOpenPrintTagData.cpp` are generated from `data/`; the NVS key `makers` holds the last used manufacturers.
     The microSD card (`src/port/OsdSd.cpp`) uses the SDMMC driver of ESP-IDF with FAT;
     `src/session/OsdDumpIndex` reads the index of the Bambu Lab dumps in pieces and keeps only
     names and UIDs. `src/session/OsdTiger` finds TigerTag products in the files of `data/tigertag`;
     `src/port/OsdTigerLoad.cpp` loads newer ones in its own task, packed with gzip, over one connection. Their
     names are also built in: `src/data/OsdTigerTagData.cpp`, generated.
     Wi-Fi (`src/port/OsdRadio.cpp`) starts with a saved network or on its page. Requests to Spoolman
     (`src/port/OsdHttp.cpp`) run in their own task; `OscJsonList` of OmniSpoolCore cuts the lists into
     elements, so that only one is in memory. HTTPS uses the certificate bundle of ESP-IDF, plus
     `/OmniSpool/ca.pem` of the card, read once per action. If no authority matches, it tries again
     with the bundle alone, for cross-signed roots. The NVS key `modes_off` holds the modes turned
     off.
     Secrets are encrypted (`src/port/OsdVault.cpp`) in the NVS name space `osd_secrets`; the key is a
     file on the card. The screens send protocol commands like the PC, over
     `src/port/OsdLink`, a third input of the sketch; `src/session` (tag watch, processes, no input
     or output) and `src/ui` are tested on the PC by the test programs `tst_device*`. The compiler
     flag `-DOSD_SCRIPT` makes a test build, never to be shipped: the PC taps by command and can
     answer the requests of the screens with another reader (`src/port/OsdScript.inc`). Tag formats,
     checks before writing, flows and Spoolman come from `OmniSpoolCore`; `src/session` only drives
     them ([layers](../docs/development.md#layers)). LVGL allocates from PSRAM (`src/port/OsdMemory.cpp`);
     the draw buffers stay in internal RAM. `cmake --build build --target update_firmware_image_<id>` renews only
     this image (`-DOMNISPOOL_BUILD_FIRMWARE=ON`, only its core).
3. **Protocol constants**: use `#include <OmniSpoolProtocol.h>` and set
   `device` to `OmniSpool-<platform>` (`addIdentity()`). Never invent your own
   command/status strings. Announce what the build supports in `ready` and
   the ping reply (`mcu`, `cmds`, `readers`, `maxline`, `maxdata`, `chips`,
   `events`, see PROTOCOL.md); a reduced build simply lists fewer commands.
   A front end that can send short frames or frames without CRC_A lists
   `bits` and `nocrc` in `readers[].raw`; the app needs both to find
   magic tags, for Bambu Lab clones and for the AMS check.
4. **Build & flash**:

   ```bash
   # ESP8266
   arduino-cli compile --fqbn esp8266:esp8266:d1_mini \
       --libraries firmware/libraries firmware/OmniSpool
   # compile and upload
   arduino-cli compile --fqbn esp8266:esp8266:d1_mini \
       --libraries firmware/libraries --upload -p COM28 firmware/OmniSpool

   # ESP32-S3 (FQBN of every chip: cmake/firmware.cmake)
   arduino-cli compile --fqbn esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=min_spiffs \
       --libraries firmware/libraries firmware/OmniSpool

   # Raspberry Pi Pico; Pico 2: rp2040:rp2040:rpipico2
   arduino-cli compile --fqbn rp2040:rp2040:rpipico \
       --libraries firmware/libraries firmware/OmniSpool

   # nRF52 boards: stop after the .hex, without adafruit-nrfutil
   arduino-cli compile --fqbn adafruit:nrf52:feather52840 \
       --build-property "recipe.objcopy.zip.pattern=cmake -E true" \
       --libraries firmware/libraries firmware/OmniSpool
   ```

   For the sidebar, add the board to `mcus()` and its pins to `chipPins()`
   or `arduinoPins()` in `src/core/hardware.cpp`. For **Flash firmware** in
   the app, add it to `cmake/firmware.cmake` (id and FQBN;
   `cmake/build_firmware.cmake` builds the shipped `.bin`, for `rp2040:`
   FQBNs `.uf2`, for AVR and nRF52 `.hex`, and `.json`), to
   `firmware/images` (see [CONTRIBUTING.md](../CONTRIBUTING.md#4-code)) and to
   `FirmwareFlasher::tool()` and `arguments()` (the settings of the board's
   Arduino core upload). Boards with a UF2 boot loader drive go to
   `Uf2Boards` instead (Board-IDs, UF2 family, application area); boards
   whose port changes around the flash (1200-baud reset, DFU) to
   `PortBoards`. Maker and toolhead boards keep their header pins, USB IDs
   and supply notes in `makerBoards()`.

5. **Document the board** on its page in [docs/hardware](../docs/hardware/README.md).
6. **Verify**: Connect in the app; the log must show "Reader ready" with
   device and firmware version (from `ready` or the automatic `ping`), then
   `select` and `scan` against a MIFARE Classic tag and `ntagread` against
   an NTAG215/216. The hardware test `tests/tst_hardware.cpp` covers the
   NTAG commands, the identification, the argument checks of all tag
   commands, `select`, `scan` and, only with
   `OMNISPOOL_TEST_SETTINGS=1` and an RC522 over SPI, the reader setting
   ([Development](../docs/development.md#tests)).

## Rules for all platforms

- Commands/status values/keys **only** from `OmniSpoolProtocol.h`. They
  are in flash (`SP_PROGMEM`): write them with `jStrP()`/`jItem()` and
  compare with `strcmp_P()`, never with the RAM functions. Only
  `OmniSpoolCore`, `OmniSpoolDevice` and `OmniSpoolUpdate` include the header without flash
  (`OscProtocol.h`, `SP_NO_PROGMEM`) and compare with `std::string`.
- Error behavior: always `status=error` with an English message, which the app
  shows (`no_tag`, `several_tags` and `tag_lost` translated), and a `code` from `SP_ERR_*`.
- Replies echo `cmd` and `id` of the request; events only after
  `subscribe`.
- One action at a time: if an action is already running, ignore further
  requests (the app only ever sends one at a time anyway).
- For new protocol features always update `PROTOCOL.md` + header first,
  then firmware, then `OmniSpoolCore`, then app and screens.
