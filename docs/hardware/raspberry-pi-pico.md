# Raspberry Pi Pico

The Pico is [tested](../test-status.md#boards-and-readers); the Pico 2 is
**experimental**. Pico and Pico W use the entry *RP2040*, Pico 2 and Pico 2 W *RP2350*.

All four boards use the same pins:

| Reader | Pico |
|---|---|
| SDA (SS) | GP17 |
| SCK | GP18 |
| MOSI | GP19 |
| MISO | GP16 |
| RST | GP20 |
| I²C SDA | GP4 |
| I²C SCL | GP5 |
| Supply | 3V3(OUT), GND |

## Flashing

A Pico that already runs OmniSpool firmware restarts into its boot loader by itself.
A new one needs a button once:

1. Hold BOOTSEL while you plug the board in. A drive `RPI-RP2` or `RP2350` appears;
   if your Linux does not mount it, OmniSpool does with udisks2, or you mount it by hand.
2. Connect only one board in this mode and click **Flash firmware**. OmniSpool copies the firmware to the drive and connects.
