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

The sidebar also lets you choose other pins and warns about boot pins. ESP32-C2 and
ESP32-C61 are not supported.

If the board does not start flashing by itself, hold BOOT, press and release EN/RST,
then release BOOT. After flashing, press EN/RST if the reader does not report.

## LCDWIKI ES3C40P

**Experimental, not tested with a reader.** ESP32-S3 board with a 4.0" touch display. It has
its own firmware image. The display shows a test screen so far, in English or German (button on
the screen, kept after a restart); it turns off after 30 seconds without a touch, and a touch turns
it on again (that touch only wakes it).

| Reader pin | Board |
|---|---|
| SDA | IIC header, IIC_SDA (GPIO16) |
| SCL | IIC header, IIC_SCL (GPIO15) |
| RST, IRQ, VEN | IO2, IO14, IO21 or IO3 (GPIO3 is a strapping pin) |

- Readers over I²C only: the SPI bus drives the display. The I²C bus also serves the touch
  controller and the audio codec, so the reader setting accepts no other SDA/SCL, no reset
  or IRQ on these pins and not their addresses (0x18, 0x38).
- Flash it as *ESP32-S3 (LCDWIKI ES3C40P)*. A reader with this firmware gets only this image;
  the general ESP32-S3 firmware would drive pins of the display and the audio codec.
