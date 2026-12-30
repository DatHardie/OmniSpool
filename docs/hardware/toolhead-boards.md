# Toolhead boards

**Experimental.** A printer's toolhead board with an RP2040 can run OmniSpool over USB,
with the reader on one of its connectors.

| Board | Reader bus (connector) | Supply there | USB power |
|-------|------------------------|--------------|-----------|
| Mellow Fly SB2040 V3 (also Max), SB2040 Pro V3 | I²C (JP12) | 3.3 V | yes |
| Mellow Fly SB2040 V1, V2, Pro | I²C (JP7) | 5 V | yes |
| Mellow Fly SHT36 V3 (also Plus, Max) | I²C (CN2) | 5 V | yes |
| LDO Nitehawk-SB V1 | I²C (IO port pads) | 3.3 V | no, needs 24 V |
| BTT EBB SB2209 USB | I²C (P9) | 5 V | no, needs 24 V |
| MKS THR36, THR42 | SPI, I²C (pads T1–T6) | none | jumper J1 USBPWR |

A 3.3 V reader on a 5 V connector needs a 3.3 V regulator.

## Wiring

Connector pin and chip pin:

| Board | I²C SDA | I²C SCL |
|-------|---------|---------|
| SB2040 V3 | JP12-3 GPIO6 | JP12-2 GPIO7 |
| SB2040 V1/V2/Pro | JP7-2 GPIO16 | JP7-1 GPIO17 |
| SHT36 V3 | CN2-3 GPIO18 | CN2-2 GPIO19 |
| Nitehawk-SB V1 | pad SU GPIO2 | pad FS GPIO3 |
| SB2209 USB | P9-4 (GPIO28 via TXS0102) | P9-3 (GPIO29 via TXS0102) |
| MKS THR36/42 | T5 GPIO22 | T6 GPIO23 |

SPI on the MKS THR36/42: SDA (SS) on T2 (GPIO17), SCK on T3 (GPIO18), MOSI on T4
(GPIO19), MISO on T1 (GPIO16), RST on T5 (GPIO22).

## Before you start

- Flashing replaces the firmware the board has. Make sure you can put it back.
- **SB2209 USB**: a level shifter on the board puts 5 V signals on the I²C connector.
- **SB2040 V1, V2, Pro**: the reader uses the header of the fan board, remove the fan
  board.
- **SB2040 V3 Max, SHT36 V3 Max**: I²C address 0x2B is taken by a chip on the board. Set a CLRC663
  to another address.
- Before the first flash several boards look the same over USB. Choose yours on the reader page;
  `omnispool-cli` needs `--board`. With the OmniSpool firmware the board names itself.

## Flashing

The first time hold BOOT while you connect USB, then click **Flash firmware**.
