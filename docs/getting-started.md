# Getting started

You need a microcontroller board, an RFID reader module, a few wires and a USB
cable; boards with an ESP8266 or ESP32 later work [without it](#5-use-the-reader-over-wi-fi). The [hardware page](hardware/README.md) lists the boards and modules. The
steps are the same for all of them: OmniSpool shows the wiring for your choice.

## 1. Build the program

There are no prebuilt binaries yet: [build OmniSpool](building.md), then start `build/OmniSpool`.

## 2. Wire the reader

Start OmniSpool and pick **Manufacturer**, **Microcontroller** and **RFID reader** in the sidebar, or type the
name of the board into **Search**. The
box **Reader wiring** then shows the board pin for every signal of the reader and
what to watch out for with this board and module, e.g. switch positions. Here for an
ESP32 with an RC522:

![Reader wiring in the sidebar](screenshots/reader-wiring.png)

1. If the box offers a **Bus**, choose SPI or I²C.
2. Unplug the board and connect every signal of the box. SDA / SS is called SDA, SS
   or NSS on the modules.
3. Connect GND and the supply voltage of the module
   ([table](hardware/readers.md)). An RC522 takes 3.3 V, **never 5 V**.

To use another pin for a signal with a list, choose it there; the reader gets it when
OmniSpool connects. Signals without a list always use the pin shown. On the Arduino Uno,
Nano, Mega 2560, Leonardo and Nano Every all pins are fixed.

The pins of all boards are also on the [hardware pages](hardware/README.md#boards),
with everything special about a board, e.g. level shifters for 5 V boards.

## 3. Flash the firmware

On Linux your user needs access to the serial port first: [Serial port on Linux](#serial-port-on-linux).

Plug the board in, pick its serial port in the sidebar and click
**Flash firmware**. OmniSpool closes the connection, writes the firmware, connects
again and checks that the reader reports the new version.

- If OmniSpool ships a newer firmware for the board, the button reads **Update firmware** with both
  versions; click it. If the reader's firmware lacks functions of this program, a dialog offers the
  update right away.
- **Other file...** writes your own file instead, e.g. from arduino-cli; its
  version is not checked.
- If no firmware for the board is shipped, the log and a message name the
  missing files, and you can choose a file. Boards without a shipped image:
  [Building](building.md#reader-firmware).
- If a board does not enter its boot loader by itself, the error message describes the buttons to press.
  If the reader has not reported about 5 s after flashing, the app reminds you to press EN/RST.
  More on ESP boards: [Flashing](hardware/esp.md#flashing).
- **Cancel flashing** appears while flashing and ends a flash tool that hangs
  or the wait for the board. The board may then have no working firmware;
  flash it again.

What differs per board (boot loader drives, buttons, 24 V) is on its
[hardware page](hardware/README.md). To build and upload the firmware
yourself, see [Building](building.md#build-the-firmware-with-arduino-cli).

## 4. Connect

After flashing OmniSpool is already connected. At later starts pick the serial port and click
**Connect**. A moment later OmniSpool logs *Reader ready*, and the sidebar shows the firmware version and the chip
the reader reports.

Then lay one tag on the reader and open **Diagnostics → Tag info**: it shows
the chip and what you can do with it. All functions are explained in the
[user guide](user-guide.md).

### Serial port on Linux

Serial ports belong to the group `uucp` (Arch) or `dialout` (Debian/Ubuntu).
Either join that group or give the logged-in user access with a udev rule in
`/etc/udev/rules.d/70-omnispool.rules`. `lsusb` shows the two IDs of your board, here
those of a CH340:

```
SUBSYSTEM=="tty", ATTRS{idVendor}=="1a86", ATTRS{idProduct}=="7523", TAG+="uaccess"
```

A CP2102, common on ESP32 boards, has `10c4` and `ea60`.

## 5. Use the reader over Wi-Fi

For boards with an ESP8266 or ESP32 (except ESP32-H2), firmware 42 or newer and a 2.4 GHz network:

1. Connect the reader over USB once and click **Wi-Fi...**. Enter your network and click **Connect and save**.
   On the LCDWIKI ES3C40P choose it on the display instead: gear → **Wi-Fi**.
2. Click **Disconnect** and choose the connection **Wi-Fi** in the sidebar. OmniSpool finds the reader by itself; click **Connect**.

Everything works as over USB, also **Flash firmware** with your own file. The USB cable then only supplies the
board.

- **Not found?** If PC and reader are in different networks behind a router, connect the reader over USB once
  while it is in its network: OmniSpool remembers its address.
- **Access password**: everyone in your network can use the reader and change its firmware. With a password set
  under **Wi-Fi...**, programs have to log in. The data itself is not encrypted, so use the reader only in a
  network you trust. Forgotten: remove it over USB.
- **Wi-Fi... → Check for new firmware** lets the reader load the latest release from GitHub, once a release exists. An ESP8266 cannot
  check that the file really comes from there.
- The reader keeps the network and its password in its flash memory, readable for anyone who has the board:
  **Forget network** before you give it away.
- One program at a time can use the reader. Network, access password and, for the LCDWIKI ES3C40P, saved tag
  passwords and the Spoolman server can only be sent over USB.

## If it does not work

| What you see | What to check |
|---|---|
| No *Reader ready* | Right port? Other program on the port? Flash the firmware, press EN/RST. |
| *Could not open ...* on Linux | Your user may lack access to the port: [Serial port on Linux](#serial-port-on-linux). |
| *The board does not start* | Unplug USB, remove the wires of the reader, plug in again. On an ESP32 no wire may be on CMD, CLK or SD0 to SD3. |
| Firmware too old | Tag functions are refused below firmware 32; click **Update firmware**. |
| Reader buttons are disabled | No reader connected, or another action is running (status bar). |
| *No reader chip found (check the wiring)* | The board answers, the reader chip does not: check wiring, 3.3 V and the reader chosen in the sidebar. |
