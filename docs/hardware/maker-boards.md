# Maker boards

**Experimental.** Labels as printed on the board. All boards run at 3.3 V and supply the
reader.

| Board | SDA (SS) | SCK | MOSI | MISO | RST | I²C SDA / SCL |
|-------|----------|-----|------|------|-----|---------------|
| Feather M0, Feather M4, Feather nRF52840 | D10 | SCK | MO | MI | D11 | SDA / SCL |
| QT Py M0 | A3 | SCK | MO | MI | A2 | SDA / SCL |
| XIAO SAMD21, XIAO nRF52840 | D3 | D8 | D10 | D9 | D2 | D4 / D5 |
| MKR WiFi 1010 | D4 | D9 | D8 | D10 | D5 | D11 / D12 |
| Nano 33 IoT | D10 | D13 | D11 | D12 | D9 | A4 / A5 |
| ItsyBitsy M4 | D10 | SCK | MO | MI | D9 | SDA / SCL |
| Metro M4 | D10 | ICSP-3 | ICSP-4 | ICSP-1 | D9 | SDA / SCL |
| Due | D10 | SPI-3 | SPI-4 | SPI-1 | D9 | D20 / D21 |
| Black Pill | A4 | A5 | A7 | A6 | B0 | B7 / B6 |

The SPI pins of the Metro M4 and the Due are only on the 6-pin header; pin 2 there is
5 V. On the Due use the Programming Port.

## Flashing

| Board | What to do |
|---|---|
| Feather M0, Feather M4, QT Py, XIAO SAMD21, ItsyBitsy M4, Metro M4 | Click **Flash firmware**. If no drive appears, press reset twice quickly. |
| Feather nRF52840, XIAO nRF52840 (also Sense) | The first time, press reset twice quickly, then click **Flash firmware**. With firmware 42 or newer on the board, pick the port and click **Flash firmware**. |
| MKR WiFi 1010, Nano 33 IoT, Due | Pick the port and click **Flash firmware**. |
| Black Pill F401CC, F411CE | Hold BOOT0, press and release NRST, release BOOT0, then click **Flash firmware**. The boot loader may fail when the chip is colder than about 25 °C. The firmware is not shipped, [build it yourself](../building.md#boards-without-a-shipped-image). |

On Linux the boot loader drive of the Feather, QT Py, XIAO, ItsyBitsy and Metro boards must
be mounted.
