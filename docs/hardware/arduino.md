# Arduino boards

The Uno, Nano, Mega 2560, Leonardo and Nano Every work only with the RC522 over SPI at these
pins. All boards but the Uno and Nano are **experimental**.

| Board | SDA (SS) | SCK | MOSI | MISO | RST |
|-------|---------:|----:|-----:|-----:|----:|
| Uno, Nano, Nano Every, Uno R4 | D10 | D13 | D11 | D12 | D9 |
| Mega 2560 | 53 | 52 | 51 | 50 | 5 |
| Leonardo | D10 | ICSP-3 | ICSP-4 | ICSP-1 | D9 |

- **D13 on the Nano** is in the other row: next to 3V3, opposite D12.
- **I²C** (A4 and A5 on the Uno and Nano) does not work with a reader on these boards, except the Uno R4.
- The RC522 runs at 3.3 V: on these boards it needs a level shifter on SDA, SCK, MOSI and RST.

**Uno R4 Minima and WiFi**: every reader module, over SPI or I²C (pins SDA and SCL); SS and RST can be chosen.
The firmware is not shipped, [build it yourself](../building.md#boards-without-a-shipped-image).
