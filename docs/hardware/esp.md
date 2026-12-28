# ESP8266 and ESP32

ESP8266, ESP32 and ESP32-S3 (on the LCDWIKI ES3C40P) are [tested](../test-status.md#boards-and-readers); the other
chips are **experimental**.

## Wiring

For the ESP8266 the labels on the board, for all others GPIO numbers. Supply: 3.3 V and GND (NodeMCU: 3V
and G).

| Chip | SDA (SS) | SCK | MOSI | MISO | RST | I²C SDA / SCL | Boot pins (level at power-up) |
|------|---------:|----:|-----:|-----:|----:|---|-------------------------------|
| ESP8266 (NodeMCU, D1 mini) | D8 | D5 | D7 | D6 | D3 | D2 / D1 | D3 and D4 HIGH, D8 LOW |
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

## Flashing

If the board does not start flashing by itself, hold BOOT, press and release EN/RST,
then release BOOT. After flashing, press EN/RST if the reader does not report.

This is needed once: from reader firmware 42 on, the running firmware takes updates itself
when the boot loader cannot be reached, unless your own build gave the board smaller
partitions. An ESP32 goes back to the firmware before if the new
one does not start. An ESP8266 cannot: do not unplug it until it reports again.

Updating an ESP32 from the PC keeps its stored Wi-Fi network and access password.

## LCDWIKI ES3C40P

This ESP32-S3 board with a touch display has its own firmware, wiring and page:
[reader with a display](lcdwiki-es3c40p.md).
