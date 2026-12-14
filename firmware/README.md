# Reader firmware: platform support

OmniSpool talks to every RFID reader over the same serial JSON
protocol ([PROTOCOL.md](PROTOCOL.md)). The Qt app is **platform-independent**
— it only knows COM ports and JSON. One sketch serves every board:

```
firmware/
├── PROTOCOL.md                          Protocol specification (binding)
├── libraries/OmniSpoolProtocol/         Shared constants (SP_CMD_/SP_ST_/SP_KEY_)
│   └── src/OmniSpoolProtocol.h
├── libraries/OmniSpoolReaders/          Reader chip drivers, SPI and I2C buses
│   └── src/
└── OmniSpool/                           the firmware
    └── OmniSpool.ino                    ESP8266, ESP32 family, RP2040, RP2350, Arduino,
                                         SAMD21, SAMD51, nRF52840, SAM3X8E, STM32F4,
                                         toolhead boards (STM32G0B1/G431/H723, RP2040)
```

- Since firmware 19 it keeps one 301-byte line buffer per serial port,
  which holds the request and then the tag data of the reply; the app
  derives the Bambu keys and splits long commands. Each platform is an
  `#if` block at the top of the sketch.
- Since firmware 22 the protocol names and the firmware's tables sit in
  flash (`PROGMEM`, `SP_PROGMEM` in the header).
- Since firmware 23 the firmware has its own reader drivers
  (`libraries/OmniSpoolReaders`, they also build on the PC for `tst_readers`).
  At boot it looks for an MFRC522 at the board's SPI pins, then on I2C at
  0x28; `cfgset` sets chip, bus and pins. 8-bit AVR boards: MFRC522 on SPI
  only, no `cfgset` (flash full).
- Since firmware 25 also a PN532 (`OsrPn532`, `OsrPn532Bus.h`; SPI or I²C
  at 0x24): per bus first an MFRC522, then a PN532. It announces no `raw`
  abilities, so the firmware runs no magic card probes and has no
  `mfcwprobe` for it. Tested with a chip model in `tst_pn532`; **not
  tested** on hardware. Not built on 8-bit AVR (same flash use as
  firmware 24).
- Since firmware 26 also a CLRC663, MFRC630 or MFRC631 (`OsrClrc663`,
  `OsrClrc663Bus.h`; SPI or I²C at 0x28–0x2B): probed first on each bus,
  by reading its version register only, since MFRC522 accesses write into
  it. PDOWN only with `cfgset`; the EEPROM is never written. No `raw`
  abilities yet, as for the PN532. Tested with a register model in
  `tst_clrc663`; **not tested** on hardware. Not built on 8-bit AVR.
- Since firmware 27 also a PN5180 (`OsrPn5180`, `OsrPn5180Bus.h`; SPI with
  BUSY and RESET_N): only through `cfgset`, never in `auto`. It
  identifies the chip by reading its EEPROM versions before it writes
  anything and never sends WRITE_EEPROM or UPDATE_RF_CONFIG. No `raw`
  abilities yet. Tested with a chip model in `tst_pn5180`; **not tested**
  on hardware. Not built on 8-bit AVR.

## Adding a new platform (checklist)

1. **Pin block**: every board gets an `#elif` block in
   `OmniSpool/OmniSpool.ino` (`SS_PIN`, `RST_PIN`, `UART_PORT`) and its name
   in `mcuName()`.
2. **Platform notes**:
   - ESP32 family (experimental; on hardware only without reader): pins and
     serial ports per chip are set with `#if` at the top of the sketch. A new
     chip needs its `ESP_RESERVED` list, the same pins as `chipPins()` in
     `src/core/hardware.cpp` (`tst_firmwareflasher` compares them).
   - RP2040/RP2350 (Pico, experimental; RP2040 on hardware only without reader):
     arduino-pico core; `Serial` is the board's USB port and sends only
     with DTR unless `ignoreFlowControl()` is set.
   - Arduino (experimental, not tested on hardware): global RAM of
     firmware 23 Uno/Nano 949 of 2048 bytes, Leonardo 912 of 2560 (254
     bytes of flash left), Mega 949 of 8192, Nano Every 810 of 6144.
   - Maker boards (experimental, not tested on hardware): one image per
     board, pins per board macro (`ADAFRUIT_FEATHER_M0_EXPRESS`,
     `SEEED_XIAO_M0`, `ARDUINO_BLACKPILL_F411CE` …). `Serial` is the USB
     port and sends only with DTR; the Due listens on the Programming Port
     (`Serial`) and the native port (`SerialUSB`). Black Pill pins are core
     indices (A4 = 4), since `PA0`–`PB1` are 192 and up. Firmware 27 flash
     use: SAMD21 44484–48516 bytes (XIAO 68540), SAMD51 48568–48940, Due
     56892, Black Pill 67584/67828, Feather nRF52840 105800, XIAO nRF52840
     96852; RAM where the core reports it: MKR WiFi 1010 4752, Nano 33 IoT
     5324, Black Pill 5892, nRF52840 8384–9688 bytes.
   - Toolhead boards (experimental, not tested on hardware): one image per
     board from the core's generic chip entry; `cmake/firmware.cmake` adds
     the board define as `FQBN+OMNISPOOL_BOARD_<name>`
     (`compiler.cpp.extra_flags`). The board block sets `SS_PIN`,
     `RST_PIN`, `OMNI_SCK`/`OMNI_MISO`/`OMNI_MOSI` (SPI moved to the
     connector), `OMNI_SDA`/`OMNI_SCL`, `OMNI_HOLD` (driven high: CS of
     other chips, the H36 V2.0 USB switch), `OMNI_LOW` (driven low: heater
     gate) and `OMNI_NO_SPI` (I²C only). STM32 pins are `digitalPin[]`
     indices of the core variant. `tst_firmwareflasher` checks the blocks
     against `makerBoards()`. Firmware 27 flash use: G0B1 76808–77040 bytes
     of 131072, G431 74900, H723 84516, RP2040 91348–92300; RAM G0B1 5544,
     G431 5540, H723 8412, RP2040 10296 bytes.
3. **Protocol constants**: use `#include <OmniSpoolProtocol.h>` and set
   `device` to `OmniSpool-<platform>` (`addIdentity()`). Never invent your own
   command/status strings. Announce what the build supports in `ready` and
   the ping reply (`mcu`, `cmds`, `readers`, `maxline`, `enc`, `events`,
   `opts`, see PROTOCOL.md); a reduced build simply lists fewer commands.
   A front end that can send short frames or frames without CRC_A lists
   `bits` and `nocrc` in `readers[].raw`; the app needs both for UFUID
   clones.
4. **Build & flash**:

   ```bash
   # ESP8266
   arduino-cli compile --fqbn esp8266:esp8266:d1_mini \
       --libraries firmware/libraries firmware/OmniSpool
   # compile and upload
   arduino-cli compile --fqbn esp8266:esp8266:d1_mini \
       --libraries firmware/libraries --upload -p COM28 firmware/OmniSpool

   # ESP32-S3 (FQBN of every chip: cmake/firmware.cmake)
   arduino-cli compile --fqbn esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default \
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
   FQBNs `.uf2`, for AVR and nRF52 `.hex`, and `.json`) and to
   `FirmwareFlasher::tool()` and `arguments()` (the settings of the board's
   Arduino core upload). Boards with a UF2 boot loader drive go to
   `Uf2Boards` instead (Board-IDs, UF2 family, application area); boards
   whose port changes around the flash (1200-baud reset, DFU) to
   `PortBoards`. Maker and toolhead boards keep their header pins, USB IDs
   and supply notes in `makerBoards()`.

5. **Document the wiring** in the sketch's header comment (pins, voltage).
6. **Verify**: Connect in the app; the log must show "Reader ready" with
   device and firmware version (from `ready` or the automatic `ping`), then
   `select` and `scan` against a MIFARE Classic tag and `ntagread` against
   an NTAG215/216. The hardware test `tests/tst_hardware.cpp` covers the
   NTAG commands, the protocol 3 frame and, with protocol 4, the argument
   checks of `mfcread`, `mfcwrite`, `raw` and `field` plus `select`, with
   protocol 5 also of `mfcwprobe`, with protocol 6 the refusals of
   `mfcwrite` with `block0` (see the main README).

## Rules for all platforms

- Commands/status values/keys **only** from `OmniSpoolProtocol.h`. They
  are in flash (`SP_PROGMEM`): write them with `jStrP()`/`jItem()` and
  compare with `strcmp_P()`, never with the RAM functions.
- Error behavior: always `status=error` with an English message — the app
  displays it verbatim — and a `code` from `SP_ERR_*`.
- Replies echo `cmd` and `id` of the request; events only after
  `subscribe`.
- One action at a time: if an action is already running, ignore further
  requests (the app only ever sends one at a time anyway).
- For new protocol features always update `PROTOCOL.md` + header first,
  then firmware, then app.
