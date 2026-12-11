# Reader firmware: platform support

OmniSpool talks to every RFID reader over the same serial JSON
protocol ([PROTOCOL.md](PROTOCOL.md)). The Qt app is **platform-independent**
— it only knows COM ports and JSON. New hardware therefore only needs one
firmware in its own folder, following this pattern:

```
firmware/
├── PROTOCOL.md                          Protocol specification (binding)
├── libraries/OmniSpoolProtocol/         Shared constants (SP_CMD_/SP_ST_/SP_KEY_)
│   └── src/OmniSpoolProtocol.h
├── esp/OmniSpool/                       one platform = one folder
│   └── OmniSpool.ino                    ESP8266 and ESP32 family
├── rp2040/OmniSpool/                    ← (Raspberry Pi Pico)
└── avr/OmniSpool/                       ← (Arduino Uno/Nano)
```

## Adding a new platform (checklist)

1. **Create the folder**: `firmware/<platform>/OmniSpool/OmniSpool.ino`
   (folder name = sketch name, Arduino rule).
2. **Copy the sketch** from the closest related platform:
   - ESP32 family (experimental, not tested on hardware): already in
     `esp/`; pins and serial ports per chip are set with `#if` at the top
     of the sketch.
   - RP2040 (Pico): also SPI + `Serial`; Mbed or Arduino-Pico core depending
     on the toolchain.
   - AVR (Uno/Nano): beware — the almost 1000-line sketch with SHA256/HKDF and a
     2048-byte buffer does **not** fit into 2 KB of RAM. Omit the Bambu
     functions via `#ifdef` or restrict them to ESP32/RP2040 targets.
3. **Protocol constants**: use `#include <OmniSpoolProtocol.h>` and set
   `doc["device"]` to `OmniSpool-<platform>`. Never invent your own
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
       --libraries firmware/libraries firmware/esp/OmniSpool
   # compile and upload
   arduino-cli compile --fqbn esp8266:esp8266:d1_mini \
       --libraries firmware/libraries --upload -p COM28 firmware/esp/OmniSpool

   # ESP32-S3 (FQBN of every chip: cmake/firmware.cmake)
   arduino-cli compile --fqbn esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default \
       --libraries firmware/libraries firmware/esp/OmniSpool
   ```

   For **Flash firmware** in the app, add the board to
   `cmake/firmware.cmake` (id and FQBN; `cmake/build_firmware.cmake` builds
   the shipped `.bin` and `.json`) and to `FirmwareFlasher::canFlash()` and `arguments()`
   (esptool chip and settings of the board's Arduino core upload).

5. **Document the wiring** in the sketch's header comment (pins, voltage).
6. **Verify**: Connect in the app; the log must show "Reader ready" with
   device and firmware version (from `ready` or the automatic `ping`), then
   `select` and `scan` against a MIFARE Classic tag and `ntagread` against
   an NTAG215/216. The hardware test `tests/tst_hardware.cpp` covers the
   NTAG commands, the protocol 3 frame and, with protocol 4, the argument
   checks of `mfcread`, `mfcwrite`, `raw` and `field` plus `select`, with
   protocol 5 also of `mfcwprobe` (see the main README).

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
