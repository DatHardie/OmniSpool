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
- Since firmware 33 ISO 15693 (NFC-V): `OsrI15` holds the tag search and
  the addressed requests for every reader chip, a driver adds `i15()`,
  `i15Field()` and `i15Frame()`. `OsrPn5180`: ASK 100 %, 26 kbit/s;
  the CRC is computed on the host, since the data sheet does not say what
  LOAD_RF_CONFIG sets. Tested with tag models after ST DS13519 Rev. 9 and
  NXP SL2S2602 Rev. 4.1 in `tst_i15` and `tst_pn5180`; **not tested** on
  hardware. Not built on 8-bit AVR.
- Since firmware 34 ISO 15693 also in `OsrClrc663`: protocol 10 and the
  register values of Table 288 (data sheet Rev. 5.4), CRC on the host.
  Two details follow the NXP NFC Reader Library v05.19.00
  (`phhalHw_Rc663_Int.c`, no code copied): the MFRC630 and MFRC631 have no
  ISO 15693 (`phhalHw_Rc663_Int_ProtocolSupport`), and TxClkMode 001 from
  Table 288 is ASK 100 % (`PHHAL_HW_CONFIG_ASK100`), although Table 30
  calls it "output pulled to 0 in any case". Tested in `tst_clrc663`;
  **not tested** on hardware.
- Since firmware 28 also the NCI chips PN7150, PN7160 and PN7161
  (`OsrPn71xx`, `OsrPn71xxBus.h`; I²C at 0x28–0x2B, PN7160B/PN7161B on
  SPI; IRQ and VEN): only through `cfgset`. One driver for NCI 1.0 and
  2.0. It resets with "keep configuration", sends no CORE_SET_CONFIG
  (EEPROM, 300 000 cycles) and reads the discovery period instead. No
  `raw` abilities for good: the chip adds parity and CRC_A. PN7150 after
  UM10936 Rev. 1.8 and NCI 1.0. PN7160: UM11495 Rev. 1.8 gives no NCI 2.0
  message formats; three details are taken from the behaviour of the
  Electronic Cats PN7150 library 3.1.1 (MIT) and Happy-Hare, no code
  copied: CORE_INIT_CMD `20 01 02 00 00` (`Electroniccats_PN7150.cpp:222`,
  `pn7160_driver.py:33`), the offsets in RF_INTF_ACTIVATED_NTF as in NCI
  1.0 (`Electroniccats_PN7150.cpp:1308-1317`, `pn7160_driver.py:1305-1345`), status
  0x14 after a 4-bit ACK (`ISO14443-3A_write_block.ino:50`). Tested with
  an NCI model in `tst_pn71xx`; **not tested** on hardware. Not built on
  8-bit AVR.
- Since firmware 35 ISO 15693 also in `OsrPn71xx`. The chip finds a tag by
  itself; then its Frame RF interface passes every request on and handles
  the CRC (UM10936 6.4.3, UM11495 7.4.3), so `OsrI15` searches through it
  as through the other chips. With several tags the chip names two; the
  driver sends both RESET TO READY, since the manuals do not say whether
  they are quiet. Without an answer for a second it starts a new discovery
  (UM10936 6.4.4). UM11495 gives 0x06 for technology and protocol only for
  NCI 1.0; the Linux kernel has the same NCI 2.0 values
  (`include/net/nfc/nci.h`, `NCI_NFC_V_PASSIVE_POLL_MODE` and
  `NCI_RF_PROTOCOL_T5T`, no code copied). Tested in `tst_pn71xx` and in
  rp2040js; **not tested** on hardware.
- Since firmware 29 also the ST25R3916 and ST25R3916B (`OsrSt25r3916`,
  `OsrSt25r3916Bus.h`; SPI mode 1 or I²C 0x50, IRQ line optional), in
  `auto` as the last chip per bus. It identifies the chip by reading the
  IC identity register before it writes anything, lets it measure the
  supply (Measure Power Supply) and sets `sup3V` only for 2.4 to 3.6 V.
  CRC_A is computed on the host. Without the IRQ line it waits the send
  time of the frame, then polls the FIFO level and reads the interrupt
  registers only once data is there (DS13541 4.3.1). The chip has no Crypto1: `OsrCrypto1` (adapted from
  M5Unit-NFC 0.2.0 and M5Utility 0.3.1, MIT) computes it, frames go out
  with parity bits from the host (`no_tx_par`), nested authentication
  included. After DS12484 Rev 8 and DS13541 Rev 11; from the behaviour of
  M5Unit-NFC 0.2.0, no code copied: the collision position counted from
  the first bit of SEL and the alignment of the first received byte
  after a split byte (`unit_ST25R3916_nfca.cpp:342-372`), and received
  parity left to the chip inside a session (`:616`, `:761-762`). No `raw`
  abilities yet. Tested with a chip model in `tst_st25r3916`, the cipher
  also against four traces of the Proxmark3 self-test
  (`tools/pm3_tests.sh:329-332`); **not tested** on hardware. Not built
  on 8-bit AVR.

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
     firmware 32 Uno/Nano 944 of 2048 bytes, Leonardo 907 of 2560 (220
     bytes of flash left), Mega 944 of 8192, Nano Every 805 of 6144.
   - Maker boards (experimental, not tested on hardware): one image per
     board, pins per board macro (`ADAFRUIT_FEATHER_M0_EXPRESS`,
     `SEEED_XIAO_M0`, `ARDUINO_BLACKPILL_F411CE` …). `Serial` is the USB
     port and sends only with DTR; the Due listens on the Programming Port
     (`Serial`) and the native port (`SerialUSB`). Black Pill pins are core
     indices (A4 = 4), since `PA0`–`PB1` are 192 and up. Firmware 32 flash
     use: SAMD21 54456–58320 bytes (XIAO 78004), SAMD51 57828–58216, Due
     66644, Black Pill 77560/77804, Feather nRF52840 121120, XIAO nRF52840
     112180; RAM where the core reports it: MKR WiFi 1010 4864, Nano 33 IoT
     5436, Black Pill 6004, nRF52840 8496–9796 bytes.
   - Toolhead boards (experimental, not tested on hardware): one image per
     board from the core's generic chip entry; `cmake/firmware.cmake` adds
     the board define as `FQBN+OMNISPOOL_BOARD_<name>`
     (`compiler.cpp.extra_flags`). The board block sets `SS_PIN`,
     `RST_PIN`, `OMNI_SCK`/`OMNI_MISO`/`OMNI_MOSI` (SPI moved to the
     connector), `OMNI_SDA`/`OMNI_SCL`, `OMNI_HOLD` (driven high: CS of
     other chips, the H36 V2.0 USB switch), `OMNI_LOW` (driven low: heater
     gate) and `OMNI_NO_SPI` (I²C only). STM32 pins are `digitalPin[]`
     indices of the core variant. `tst_firmwareflasher` checks the blocks
     against `makerBoards()`. Firmware 32 flash use: G0B1 87368–87652 bytes
     of 131072, G431 84840, H723 94500, RP2040 101308–102252; RAM G0B1 5656,
     G431 5652, H723 8524, RP2040 10396 bytes.
3. **Protocol constants**: use `#include <OmniSpoolProtocol.h>` and set
   `device` to `OmniSpool-<platform>` (`addIdentity()`). Never invent your own
   command/status strings. Announce what the build supports in `ready` and
   the ping reply (`mcu`, `cmds`, `readers`, `maxline`, `maxdata`, `chips`,
   `events`, see PROTOCOL.md); a reduced build simply lists fewer commands.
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
   FQBNs `.uf2`, for AVR and nRF52 `.hex`, and `.json`), to
   `firmware/images` (see [CONTRIBUTING.md](../CONTRIBUTING.md#4-code)) and to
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
   NTAG commands, the identification, the argument checks of all tag
   commands, `select`, `scan` and the reader setting (see the main README).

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
