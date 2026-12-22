# Getting started

You need a microcontroller board, an RFID reader module, a few wires and a USB
cable. This page shows it with an ESP8266 board (NodeMCU or D1 mini) and an
RC522; the wiring of other boards and readers is on the
[hardware pages](hardware/README.md), the other steps are the same.

## 1. Wire the reader

Both boards label the pins D0–D8 the same way:

| NodeMCU / D1 mini | RC522 | Note |
|---------|-------|------|
| D5 (GPIO14, SCK) | SCK | |
| D6 (GPIO12, MISO) | MISO | |
| D7 (GPIO13, MOSI) | MOSI | |
| D8 (GPIO15) | SDA (SS) | boot pin, must be LOW at power-up |
| D3 (GPIO0) | RST | boot pin, must be HIGH at power-up |
| 3V3 (NodeMCU: 3V) | 3.3V | **never 5 V** |
| GND (NodeMCU: G) | GND | |

## 2. Build the program

There are no prebuilt binaries yet. With CMake, a compiler and Qt 6.7 or
newer installed:

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt install path>
cmake --build build
```

Options, packages and Windows notes: [Building](building.md).

## 3. Flash the firmware

Start OmniSpool, pick the microcontroller and the serial port in the sidebar
and click **Flash firmware**. OmniSpool closes the connection, writes the
firmware, connects again and checks that the reader reports the new version.

- **Update firmware**: after every connection OmniSpool compares the reader's
  firmware with the one it ships for that board. If the shipped one is newer, the sidebar shows the update; if the
  reader's protocol is too old for this program, a dialog offers it right
  away. OmniSpool needs reader firmware 32 (protocol 16) or newer.
- **Other file...** writes your own file instead, e.g. from arduino-cli; its
  version is not checked.
- If no firmware for the board is shipped, the log and a message name the
  missing files, and you can choose a file. Boards without a shipped image:
  [Building](building.md#reader-firmware).
- If a board does not enter its boot loader by itself (no auto-reset
  circuit, or DTR/RTS not passed on), the flash question and the error
  message describe the BOOT and EN/RST buttons. If the reader has not
  reported about 5 s after flashing, the app reminds you to press EN/RST.
- **Cancel flashing** appears while flashing and ends a flash tool that hangs
  or the wait for the board. The board may then have no working firmware;
  flash it again.

What differs per board (boot loader drives, buttons, 24 V) is on its
[hardware page](hardware/README.md). To build and upload the firmware
yourself, see [Building](building.md#build-the-firmware-with-arduino-cli).

## 4. Connect

Pick the serial port and click **Connect**. About 1.5 s later OmniSpool
checks the reader with a ping and logs *Reader ready (device, firmware
version)*; if the reader announces itself first, the ping is skipped. The
sidebar switches to the chip the reader reports and logs the change.

Then lay a tag on the reader and open **Diagnostics → Tag info**: it shows
the chip and what you can do with it. All functions are explained in the
[user guide](user-guide.md).

### Serial port on Linux

Serial ports belong to the group `uucp` (Arch) or `dialout` (Debian/Ubuntu).
Either join that group or give the logged-in user access with a udev rule,
e.g. for the CH340 of the NodeMCU in

`/etc/udev/rules.d/70-omnispool-ch340.rules`:

```
SUBSYSTEM=="tty", ATTRS{idVendor}=="1a86", ATTRS{idProduct}=="7523", TAG+="uaccess"
```

Many ESP32 boards have a CP2102 instead: `10c4` and `ea60`.

## If it does not work

| What you see | What to check |
|---|---|
| No *Reader ready* | Right port? Other program on the port? Flash the firmware, press EN/RST. |
| *The board does not start* | Unplug USB, remove the wires of the reader, plug in again. On an ESP32 no wire may be on CMD, CLK or SD0 to SD3. |
| Firmware too old | Tag functions are refused below firmware 32; click **Update firmware**. |
| Reader buttons are disabled | No reader connected, or another action is running (status bar). |
| *No reader chip found (check the wiring)* | The board answers, the reader chip does not: check wiring, 3.3 V and the reader chosen in the sidebar. |
