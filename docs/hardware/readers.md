# Reader modules

The board pages list the SPI and I²C pins of each board ([overview](README.md)).
Pick the reader in the sidebar; for readers with SPI and I²C also the bus. The
sidebar then shows every wire.

All readers use 3.3 V signals. On 5 V boards (Uno, Nano, Mega, Leonardo, Nano
Every, Uno R4) put a level shifter in between. Tested on hardware with
MIFARE Classic and NTAG tags: the RC522 over SPI, the PN532 over I²C and the
CLRC663 over SPI. The NTAGs were clones.

| Reader | SPI wires | I²C address | Settings on the module |
|---|---|---|---|
| RC522 | SDA (SS), SCK, MOSI, MISO, RST | 0x28–0x2F, only modules changed for I²C | 3.3 V only, **never 5 V** |
| M5Stack RFID2 | – | 0x28 | none |
| PN532 (Elechouse V3) | SS, SCK, MOSI, MISO | 0x24 | SPI: switch 1 OFF, 2 ON. I²C: 1 ON, 2 OFF. On 3.3 V boards supply it with 3.3 V |
| PN532 with the switches SET0, SET1 (ITEAD) | SS, SCK, MOSI, MISO | 0x24 | SPI: SET0 on L, SET1 on H. I²C: SET0 on H, SET1 on L. On 3.3 V boards supply it with 3.3 V |
| CLRC663 (Elechouse V1) | SS, SCK, MOSI, MISO | 0x2B; 0x28–0x2A with J1, J2 bridged | SPI: switch 1 OFF, 2 OFF. I²C: 1 ON, 2 ON. 5 V on pin 5V |
| CLRC663 with the pins NSS/SDA, SCK/SCL, SD and 3.3V | NSS, SCK, MOSI, MISO | – | SPI as delivered. SD to GND, supply 3.3 V |
| PN5180 | SS, SCK, MOSI, MISO, BUSY, RST | – | 5 V (up to 250 mA) **and** 3.3 V |
| PN7150 (Elechouse) | – | 0x28–0x2B, plus IRQ, VEN | VBAT 3–5 V, PVDD 3.3 V |
| PN7160 (Elechouse) | SS, SCK, MOSI, MISO, IRQ, VEN | 0x28–0x2B, plus IRQ, VEN | VDD 3.3 V, VANT 3.3 V or 5 V |
| ST25R3916 (Elechouse), M5Stack NFC Unit | SS, SCK, MOSI, MISO, IRQ optional | 0x50 | 5 V supply. I²C: close the solder pad "I2C" |

## Check before you apply power

- **CLRC663, pin 3V3**: the module's schematic calls it an input, its manual an
  output. Connect only 5 V and measure the pin before you wire it.
- **PN7160, 5 V on VANT**: the schematic shows a bridge (R25) between VDD and VANT.
  Make sure the two are not connected before you apply 5 V. The RF supply setting stored
  in the chip must fit the voltage on VANT; OmniSpool does not change it.
- **PN7160 over I²C**: the module has no pull-up resistors, add them to SDA and SCL.
- **PN5180 on an Arduino Nano 33 IoT or MKR WiFi 1010**: the 5 V pin of the Nano
  33 IoT needs the solder bridge SJ1; on the MKR measure the pin first.

## What to expect

- **Magic cards**: only the RC522, the RFID2, the PN532 and the CLRC663 detect and clone them.
  For the PN5180 and ST25R3916 this is switched off until it is tested; the
  PN7150 and PN7160 cannot do it.
- **NFC-V tags** (ISO 15693) need a PN5180, CLRC663, PN7150 or PN7160.
- The PN7150 and PN7160 look for tags once per second, so finding one takes a moment.
