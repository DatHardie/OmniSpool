# ESP8266 and ESP32

## ESP8266

NodeMCU and D1 mini: wiring in [Getting started](../getting-started.md#1-wire-the-reader).
Tested on a NodeMCU Lolin V3. Readers over I²C: SDA on D2, SCL on D1.

## ESP32

**Experimental.** Wiring (GPIO numbers), 3.3 V and GND as for the ESP8266:

| Chip | SDA (SS) | SCK | MOSI | MISO | RST | I²C SDA / SCL | Boot pins (level at power-up) |
|------|---------:|----:|-----:|-----:|----:|---|-------------------------------|
| ESP32 | 5 | 18 | 23 | 19 | 4 | 21 / 22 | GPIO0 HIGH, GPIO12 LOW |
| ESP32-S2 | 34 | 36 | 35 | 37 | 4 | 8 / 9 | GPIO0 HIGH, GPIO45 LOW |
| ESP32-S3 | 10 | 12 | 11 | 13 | 4 | 8 / 9 | GPIO0 HIGH, GPIO45 LOW |
| ESP32-C3 | 7 | 4 | 6 | 5 | 3 | 8 / 9 | GPIO2 and GPIO9 HIGH |
| ESP32-C5 | 6 | 10 | 8 | 9 | 4 | 0 / 1 | GPIO28 HIGH |
| ESP32-C6 | 18 | 21 | 19 | 20 | 3 | 23 / 22 | GPIO9 HIGH |
| ESP32-H2 | 0 | 10 | 25 | 11 | 4 | 12 / 22 | GPIO9 HIGH |
| ESP32-P4 | 26 | 36 | 32 | 33 | 4 | 7 / 8 | GPIO35 HIGH |
| ESP32-S31 | 37 | 40 | 38 | 39 | 4 | 2 / 3 | GPIO61 HIGH |

On the ESP32 leave the pins CMD, CLK and SD0 to SD3 (D0 to D3) free. They belong to the flash
chip: with a wire on them the board does not start (`flash read err`). CMD is next to 5V.

The sidebar also lets you choose other pins and warns about boot pins. ESP32-C2 and
ESP32-C61 are not supported.

If the board does not start flashing by itself, hold BOOT, press and release EN/RST,
then release BOOT. After flashing, press EN/RST if the reader does not report.

## LCDWIKI ES3C40P

**Experimental**, tested with a CLRC663 over SPI, MIFARE Classic and NTAG tags. ESP32-S3 board with a 4.0" touch display.
It has its own firmware image and works without a PC: the display shows the tag on the reader
(chip, UID and the filament of OpenSpool, OpenPrintTag and Bambu Lab tags), writes OpenSpool and
OpenPrintTag tags, clones Bambu Lab tags and resets tags. The gear opens the settings: when the
display turns off (30 seconds as delivered) and the language, English or German. A touch or a new tag
wakes the display; that touch does nothing else.

- **OpenSpool and OpenPrintTag**: choose manufacturer, material and color from the built-in
  SpoolmanDB list, or enter your own values. Write protection is none, a permanent lock or a
  password saved on the board (see Tag passwords below).
- **OpenPrintTag** needs a [reader for NFC-V](readers.md), not tested. It always writes a new spool
  and asks before it replaces data.
- **Read Bambu tag** saves the dump of an original tag on a microSD card, as
  `OmniSpool/bambu_scans/<UID>.json`. The app uses it once you copy it into your
  [own dumps](../user-guide.md#where-your-data-is).
- **Clone Bambu tag** writes a dump onto an empty [magic tag](../user-guide.md#bambu-lab) and needs an
  RC522. Choose material and color from OmniSpool's collection, or one of your own scans. For the
  collection, copy the folder `data/bambu_dumps` with its `index.json` to `OmniSpool/bambu_dumps` on
  the card. Every clone from the collection gets the UID of another dump. After reading an original
  tag, **Clone this tag** copies it. Only Gen 2/CUID is tested.
- **Spoolman** lists the spools of your server. Open a spool to link the tag on the reader, to unlink
  it, or to write the spool's data as OpenSpool or OpenPrintTag.
- Tags with a password can be written, and NTAG and MIFARE Classic tags reset, if the board has saved
  the password for the tag. With write protection **None**, writing removes the password.
- Turn off what you do not use under gear → **Start screen**.
- With a speaker on the 2-pin connector the board plays a tone when a tag is placed and, when it
  reads, writes, clones or resets a tag, for success, for a refusal or an error, and for a question.
  Another sound runs as long as it works on the tag: hold the tag still. The sound also stops when the
  tag loses contact and during a question. You may lift the tag to answer; put it back within 10
  seconds. Choose each sound, or none, and the volume under gear → **Tones**. Commands from the PC and
  reading on the start screen make no sound, except for the placed tag. The speaker: 8 Ω with 1.5 W or
  4 Ω with 2 W. Not tested: whether it can be heard.

The microSD card needs FAT32; cards over 32 GB are usually sold with exFAT. The board never
formats a card and never replaces a complete dump.

**Wi-Fi** (gear → Wi-Fi): 2.4 GHz networks, open or with WPA2 or WPA3 (WPA3 not tested). The board
saves one network, encrypted; the key is on the microSD card in `OmniSpool/device-key.txt`. Keep a
copy of this file in a safe place: without it, saved passwords are lost. Without a card the board
forgets the network at the next start. Whoever has the board and the card can read the password, and
so can malware on a PC the board is plugged into.

**Spoolman** (gear → Spoolman) needs Wi-Fi and Spoolman 0.27.0 or newer. Enter the address with
`http://` or `https://` and port, for example `http://spoolman.local:7912`. Address and login are
saved like the Wi-Fi password. With `http://` a login goes over the network unencrypted, so the
display asks first. For `https://` with a certificate from an authority of your own, or a self-signed
one, save that certificate as `OmniSpool/ca.pem` (PEM, at most 8 KB) on the card. The board does not
notice expired or revoked certificates.

**Tag passwords** (gear → Tag passwords) are saved like the Wi-Fi password and need the card. To
protect a tag, choose **Write protection → Password** and a saved password or a new random one. The
display never shows the digits. Export new passwords: if the board is lost, or the card
without a copy of its key file, these tags stay read-only for good. Writing with protection **None**
asks before it removes a password.

- **From the PC over USB**: in OmniSpool choose **Passwords → Send to the display device**, then
  confirm on the display. The passwords go over the cable in clear text. Confirm only what you have
  just started yourself.
- **Import**: in OmniSpool choose **Passwords → Export NTAG passwords**, tick **For the display
  device** and copy the file to `OmniSpool/passwords` on the card. Then delete the file, on the
  display or on the PC.
- **Export** writes `OmniSpool/passwords/omnispool-passwords-001.json` (then 002 and so on), which
  OmniSpool and other boards can import. The export password needs 12 characters; the display can
  suggest one.

There is room for 47 passwords with one tag each, more with short names.

The PC and the display share the reader, first come, first served: during a process on the display
the PC gets the error `busy`. The display waits while the PC uses the reader and goes on 3 seconds
after the last command, even if the PC still shows a question: finish there first.

Plug the reader in before switching the board on. A reader that is unplugged later is not noticed.

Connect the reader over I²C or SPI. The board looks for it on I²C first.

| I²C | Board |
|---|---|
| SDA | IIC connector, IO16 |
| SCL | IIC connector, IO15 |
| IRQ, VEN | the other connector: IRQ to IO3, VEN to IO2 |
| 3.3 V, GND | IIC connector |

| SPI | Board |
|---|---|
| SS (NSS, SDA) | IO21 |
| SCK (SCL) | IO14 |
| MOSI | IO2 |
| MISO | IO3 |
| 3.3 V, GND | IIC connector: the connector with IO2 to IO21 carries only signals |

- Connect RST of an RC522 to 3.3 V. Over SPI the PN5180 does not fit, and the PN7160 fits only
  over I²C.
- The I²C bus also serves the touch controller and the audio codec, so the reader setting accepts
  no other SDA/SCL, no reset or IRQ on these pins and not their addresses (0x18, 0x38).
- Flash it as *ESP32-S3 (LCDWIKI ES3C40P)*. A reader with this firmware gets only this image;
  the general ESP32-S3 firmware would drive pins of the display and the audio codec.
