# Raspberry Pi Pico

Tested on a Pico with an RC522 ([test status](../test-status.md#boards-and-readers)); the Pico 2 is
**experimental**. Pico and Pico W use the entry *RP2040*, Pico 2 and Pico 2 W *RP2350*.

| Board | SDA (SS) | SCK | MOSI | MISO | RST | I²C SDA / SCL | Supply |
|-------|---------:|----:|-----:|-----:|----:|---|---|
| Pico, Pico W, Pico 2, Pico 2 W | GP17 | GP18 | GP19 | GP16 | GP20 | GP4 / GP5 | 3V3(OUT), GND |

## Flashing

A Pico that already runs OmniSpool firmware restarts into its boot loader by itself.
A new one needs a button once:

1. Hold BOOTSEL while you plug the board in. A drive `RPI-RP2` or `RP2350` appears;
   if your Linux does not mount it, OmniSpool does with udisks2, or you mount it by hand.
2. Connect only one board in this mode and click **Flash firmware**. OmniSpool copies the firmware to the drive and connects.
