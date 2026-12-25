# Toolhead boards

**Experimental.** A printer's toolhead board can run OmniSpool over USB, with the reader on
one of its connectors.

| Board | Chip | Reader bus (connector) | Supply there | USB power |
|-------|------|------------------------|--------------|-----------|
| FYSETC H36 Combo V1.3 | STM32G0B1 | SPI, I²C (P2, P3) | 3.3 V | yes |
| BTT EBB SB2209 CAN, SB2240 CAN | STM32G0B1 | SPI, I²C (P18) | 5 V | jumper JP3 USB_5V |
| BTT EBB36 CAN V1.1/V1.2 | STM32G0B1 | I²C (P8) | 5 V | jumper JP3 VUSB |
| BTT EBB42 CAN V1.1/V1.2 | STM32G0B1 | SPI (P7, P8, P10), I²C (P8) | 5 V | jumper JP3 VUSB |
| BTT EBB36 Gen2, EBB42 Gen2 | STM32G0B1 | I²C (P14) | 5 V | no, needs 24 V |
| LDO Nitehawk-SB V2 | STM32G0B1 | I²C (P10) | 3.3 V | no, needs 24 V |
| FYSETC H36 Combo V2.0 | STM32G431 | I²C (P2) | 3.3 V | yes |
| BTT EBB PRO R1 | STM32H723 | SPI, I²C (FPC) | 3.3 V | no, needs 24 V |
| Mellow Fly SB2040 V3, SB2040 Pro V3 | RP2040 | I²C (JP12) | 3.3 V | yes |
| Mellow Fly SB2040 V1, V2, Pro | RP2040 | I²C (JP7) | 5 V | yes |
| Mellow Fly SHT36 V3 (also Plus, Max) | RP2040 | I²C (CN2) | 5 V | yes |
| LDO Nitehawk-SB V1 | RP2040 | I²C (IO port pads) | 3.3 V | no, needs 24 V |
| BTT EBB SB2209 USB | RP2040 | I²C (P9) | 5 V | no, needs 24 V |
| MKS THR36, THR42 | RP2040 | SPI, I²C (pads T1–T6) | none | jumper J1 USBPWR |

A 3.3 V reader on a 5 V connector needs a 3.3 V regulator.

## Wiring

Connector pin and chip pin:

| Board | SDA (SS) | SCK | MOSI | MISO | RST | I²C SDA / SCL |
|-------|----------|-----|------|------|-----|---------------|
| H36 V1.3 | P3-2 PB6 | P2-5 PB3 | P2-3 PB5 | P2-4 PB4 | P3-4 PD2 | P2-4 PB4 / P2-5 PB3 |
| SB2209, SB2240 | P18-3 PA10 | P18-4 PB10 | P18-5 PB11 | P18-6 PB2 | P18-8 PA8 | P18-3 PA10 / P18-7 PA9 |
| EBB42 V1.x | P7-3 PB9 | P8-3 PB3 | P10-2 PB5 | P8-4 PB4 | P7-5 PB8 | P8-4 PB4 / P8-3 PB3 |
| EBB PRO R1 | FPC-15 PB0 | FPC-8 PC10 | FPC-10 PC12 | FPC-9 PC11 | FPC-16 PC5 | FPC-14 PB9 / FPC-13 PB8 |
| MKS THR36/42 | T2 GPIO17 | T3 GPIO18 | T4 GPIO19 | T1 GPIO16 | T5 GPIO22 | T5 GPIO22 / T6 GPIO23 |
| EBB36 V1.x | – | – | – | – | – | P8-4 PB4 / P8-3 PB3 |
| EBB36 Gen2 | – | – | – | – | – | P14-4 PA6 / P14-3 PA7 |
| EBB42 Gen2 | – | – | – | – | – | P14-4 PA10 / P14-3 PA9 |
| Nitehawk-SB V2 | – | – | – | – | – | P10-3 PB4 / P10-4 PB3 |
| H36 V2.0 | – | – | – | – | – | P2-5 PB7 / P2-4 PA15 |
| SB2040 V3 | – | – | – | – | – | JP12-3 GPIO6 / JP12-2 GPIO7 |
| SB2040 V1/V2/Pro | – | – | – | – | – | JP7-2 GPIO16 / JP7-1 GPIO17 |
| SHT36 V3 | – | – | – | – | – | CN2-3 GPIO18 / CN2-2 GPIO19 |
| Nitehawk-SB V1 | – | – | – | – | – | pad SU GPIO2 / pad FS GPIO3 |
| SB2209 USB | – | – | – | – | – | P9-4 / P9-3 (GPIO28/29 via TXS0102) |

## Before you start

- Flashing replaces the firmware the board has, on STM32 boards also its boot loader. Make sure you can put them
  back.
- **SB2209 USB**: a level shifter on the board puts 5 V signals on the I²C connector.
- **EBB36 and EBB42 V1.1**: disconnect 24 V before flashing. The chip's boot loader
  switches the heater output on.
- **EBB PRO R1**: schematic and pinout image number the FPC pins in opposite order. Find
  pin 1 with a continuity test.
- **SB2040 V1, V2, Pro**: the reader uses the header of the fan board, remove the fan
  board.
- **SB2040 V3 Max, SHT36 V3 Max**: I²C address 0x2B is taken by a chip on the board. Set a CLRC663,
  PN7150 or PN7160 to another address.
- **H36 V1.3**: the headers have 2.0 mm pitch.
- Several boards look the same over USB. Choose yours in the sidebar; `omnispool-cli`
  needs `--board`.

## Flashing

- **STM32 boards**: hold BOOT (BOOT0), press and release RESET, release BOOT, then click
  **Flash firmware**. The firmware is not shipped,
  [build it yourself](../building.md#boards-without-a-shipped-image). Boards with an
  STM32G0B1 may ignore BOOT once firmware is on them; we have not tested this.
- **RP2040 boards**: the first time hold BOOT while you connect USB, then click
  **Flash firmware**.
