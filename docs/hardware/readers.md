# Reader modules

The board pages list the SPI and I²C pins of each board ([overview](README.md)).
Pick the reader on the reader page; for readers with SPI and I²C also the bus. The
page then shows every wire.

All readers use 3.3 V signals. On 5 V boards (Uno, Nano, Mega, Leonardo, Nano
Every, Uno R4) put a level shifter in between. What is tested on hardware:
[test status](../test-status.md#boards-and-readers).

SPI always needs SDA (SS), SCK, MOSI and MISO, I²C needs SDA and SCL. The table names what comes on top. The
M5Stack RFID2 and the PN7150 work only over I²C, the PN5180 only over SPI.

| Reader | Extra wires | I²C address | Supply |
|---|---|---|---|
| RC522 | RST (SPI) | 0x28–0x2F | 3.3 V, **never 5 V** |
| M5Stack RFID2 | – | 0x28 | 5 V |
| PN532 | – | 0x24 | 3.3–5 V |
| CLRC663 | – | 0x28–0x2B | 3.3 V or 5 V |
| MFRC630, 631 | – | 0x28–0x2B | see the module |
| PN5180 | BUSY, RST | – | 5 V **and** 3.3 V |
| PN7150 | IRQ, VEN | 0x28–0x2B | 3.3 V **and** 3–5 V |
| PN7160 | IRQ, VEN | 0x28–0x2B | 3.3 V |
| ST25R3916 | IRQ, optional | 0x50 | 5 V |

## Settings on the module

- **RC522**: I²C only with modules changed for it.
- **PN532 (Elechouse V3)**: for SPI switch 1 OFF and 2 ON, for I²C 1 ON and 2 OFF.
- **PN532 with SET0 and SET1 (ITEAD)**: for SPI SET0 on L and SET1 on H, for I²C SET0 on H and SET1 on L.
- **Every PN532** on a 3.3 V board: supply it with 3.3 V.
- **CLRC663 (Elechouse V1)**: for SPI both switches OFF, for I²C both ON. 5 V on pin 5V. The I²C address is
  0x2B, with J1 and J2 bridged 0x28 to 0x2A.
- **CLRC663 with the pins NSS/SDA, SCK/SCL, SD and 3.3V**: only SPI, set as delivered. SD to GND, supply 3.3 V.
- **MFRC630, MFRC631**: switches as the module says. On the reader page pick **CLRC663 / MFRC630**.
- **PN5180**: the 5 V need up to 250 mA.
- **PN7150 (Elechouse)**: 3–5 V on VBAT, 3.3 V on PVDD.
- **PN7160 (Elechouse)**: 3.3 V on VDD, 3.3 V or 5 V on VANT.
- **ST25R3916 (Elechouse)**: SPI as delivered, for I²C close the solder pad "I2C".
- **M5Stack NFC Unit** (ST25R3916): only I²C, it has no IRQ pin.

## Check before you apply power

- **CLRC663, pin 3V3**: the module's schematic calls it an input, its manual an
  output. Connect only 5 V and measure the pin before you wire it.
- **PN7160, 5 V on VANT**: the schematic shows a bridge (R25) between VDD and VANT.
  Make sure the two are not connected before you apply 5 V. The RF supply setting stored
  in the chip must fit the voltage on VANT; OmniSpool does not change it.
- **PN7160, DWL**: leave this pin open.
- **PN7160 over I²C**: the module has no pull-up resistors, add 2.2 kΩ from SDA and SCL to 3.3 V.

## What to expect

Which tags each reader can handle: [overview](README.md#reader-modules).
The PN7150 and PN7160 look for tags once per second, so finding one takes a moment.
