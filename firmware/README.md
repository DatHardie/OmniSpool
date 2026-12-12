# Reader firmware: platform support

OmniSpool talks to every RFID reader over the same serial JSON
protocol ([PROTOCOL.md](PROTOCOL.md)). The Qt app is **platform-independent**
— it only knows COM ports and JSON. The firmware comes in two classes:

```
firmware/
├── PROTOCOL.md                          Protocol specification (binding)
├── libraries/OmniSpoolProtocol/         Shared constants (SP_CMD_/SP_ST_/SP_KEY_)
│   └── src/OmniSpoolProtocol.h
├── OmniSpool/                           full firmware, 32-bit boards
│   └── OmniSpool.ino                    ESP8266, ESP32 family, RP2040, RP2350
└── OmniSpoolLite/                       ← reduced firmware, 8-bit boards (Arduino Uno/Nano)
```

- **OmniSpool** runs on 32-bit boards. Since firmware 19 it keeps one
  301-byte line buffer per serial port, which holds the request and then
  the tag data of the reply; the app derives the Bambu keys and splits long
  commands. Each platform is an `#if` block at the top of the sketch.
- **OmniSpoolLite** (planned) is a separate sketch for boards with about
  2 KB of RAM: fewer commands, no Bambu functions, shorter lines. Code both
  sketches need moves into a library under `libraries/` once it is written.

## Adding a new platform (checklist)

1. **Pick the class**: a 32-bit board gets an `#elif` block in
   `OmniSpool/OmniSpool.ino` (`SS_PIN`, `RST_PIN`, `UART_PORT`) and its name
   in `mcuName()`; an 8-bit board goes to `OmniSpoolLite/` (folder name =
   sketch name, Arduino rule).
2. **Platform notes**:
   - ESP32 family (experimental, not tested on hardware): pins and serial
     ports per chip are set with `#if` at the top of the sketch.
   - RP2040/RP2350 (Pico, experimental, not tested on hardware):
     arduino-pico core; `Serial` is the board's USB port and sends only
     with DTR unless `ignoreFlowControl()` is set.
   - AVR: firmware 21 compiled with a test pin block (2026-12-12, size
     only, not run): Uno/Nano (ATmega328P) 1918 of 2048 bytes global RAM,
     too little left for the stack; Leonardo (ATmega32U4) 1883 of 2560
     bytes with 99 % of the flash (28388 of 28672 bytes); Mega 2560 1918
     of 8192 bytes; Nano Every (ATmega4809) 802 of 6144 bytes (firmware
     20: 1907, 1870 with 28174 flash, 1907, 795). On the classic AVR the string
     constants (1216 bytes `.data` on the Uno) still sit in RAM. Whether
     8-bit boards get the same sketch or `OmniSpoolLite` is decided later.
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
   ```

   For the sidebar, add the board to `mcus()` and its pins to `chipPins()`
   in `src/core/hardware.cpp`. For **Flash firmware** in the app, add it to
   `cmake/firmware.cmake` (id and FQBN; `cmake/build_firmware.cmake` builds
   the shipped `.bin`, for `rp2040:` FQBNs `.uf2`, and `.json`) and to
   `FirmwareFlasher::canFlash()` and `arguments()` (esptool chip and
   settings of the board's Arduino core upload). Boards with a UF2 boot
   loader drive go to `isUf2()` and `uf2Problem()` instead (Board-ID and
   UF2 family).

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

- Commands/status values/keys **only** from `OmniSpoolProtocol.h`.
- Error behavior: always `status=error` with an English message — the app
  displays it verbatim — and a `code` from `SP_ERR_*`.
- Replies echo `cmd` and `id` of the request; events only after
  `subscribe`.
- One action at a time: if an action is already running, ignore further
  requests (the app only ever sends one at a time anyway).
- For new protocol features always update `PROTOCOL.md` + header first,
  then firmware, then app.
