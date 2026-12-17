# Arduino boards

**Experimental.** The Uno, Nano, Mega 2560, Leonardo and Nano Every work only with the
RC522 over SPI at these pins:

| Board | SDA (SS) | SCK | MOSI | MISO | RST |
|-------|---------:|----:|-----:|-----:|----:|
| Uno, Nano, Nano Every, Uno R4 | D10 | D13 | D11 | D12 | D9 |
| Mega 2560 | 53 | 52 | 51 | 50 | 5 |
| Leonardo | D10 | ICSP-3 | ICSP-4 | ICSP-1 | D9 |

The RC522 runs at 3.3 V: on these boards it needs a level shifter on SDA, SCK, MOSI and
RST.

**Uno R4 Minima and WiFi**: also readers over I²C on the pins SDA and SCL. The firmware is not shipped,
[build it yourself](../building.md#boards-without-a-shipped-image).

More Arduino boards: [Maker boards](maker-boards.md).
