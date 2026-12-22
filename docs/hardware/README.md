# Hardware

A reader is a small microcontroller board with an RFID reader module, connected
to the computer over USB.

**Our recommendation:** ESP8266 NodeMCU with an RC522 module
([Getting started](../getting-started.md)). It is the combination we test every
version with. Everything else is marked *(experimental)* in the sidebar: it
builds and passes automated tests, but has not been tried with a reader yet,
except a Raspberry Pi Pico with an RC522, an ESP32 with a PN532 and the
LCDWIKI ES3C40P with a CLRC663 ([test status](../test-status.md)).
Reports are welcome.

## Boards

| Boards | Page |
|---|---|
| ESP8266 (NodeMCU, D1 mini) and ESP32, -S2, -S3, -C3, -C5, -C6, -H2, -P4, -S31; LCDWIKI ES3C40P | [ESP8266 and ESP32](esp.md) |
| Raspberry Pi Pico, Pico W, Pico 2, Pico 2 W | [Raspberry Pi Pico](raspberry-pi-pico.md) |
| Arduino Uno, Nano, Mega 2560, Leonardo, Nano Every, Uno R4 ¹ | [Arduino](arduino.md) |
| Adafruit Feather, QT Py, ItsyBitsy, Metro; Seeed XIAO; Arduino MKR WiFi 1010, Nano 33 IoT, Due; WeAct Black Pill ¹ | [Maker boards](maker-boards.md) |
| BTT EBB, FYSETC H36, LDO Nitehawk-SB, Mellow SB2040 and SHT36, MKS THR ¹ | [Toolhead boards](toolhead-boards.md) |

¹ The licenses do not allow us to ship the firmware for the Uno R4 and the boards
with an STM32 chip. [Build it yourself](../building.md#boards-without-a-shipped-image).

## Reader modules

| Reader | Bus | Extra wires | Supply | MIFARE Classic | NTAG | Magic cards | NFC-V |
|---|---|---|---|---|---|---|---|
| RC522 | SPI, I²C | RST | 3.3 V | ✅ | ☑️ | ✅ | ❌ |
| M5Stack RFID2 | I²C | – | 5 V | ☑️ | ☑️ | ☑️ | ❌ |
| PN532 | SPI, I²C | – | 3.3–5 V | ☑️ | ✅ | not yet | ❌ |
| CLRC663 | SPI, I²C | – | 3.3 V or 5 V, see the module | ✅ | ☑️ | not yet | ☑️ |
| MFRC630, MFRC631 | SPI, I²C | – | 5 V | ☑️ | ☑️ | not yet | ❌ |
| PN5180 | SPI | BUSY, RST | 5 V and 3.3 V | ☑️ | ☑️ | not yet | ☑️ |
| PN7150, PN7160 | I²C, PN7160 also SPI | IRQ, VEN | 3.3 V, RF part up to 5 V | ☑️ | ☑️ | ❌ | ☑️ |
| ST25R3916 | SPI, I²C | IRQ (optional) | 5 V | ☑️ | ☑️ | not yet | ⏳ |

✅ tested on hardware · ☑️ implemented, not tested · ❌ not possible · ⏳ planned

Wiring and switch positions: [Reader modules](readers.md). The Uno, Nano, Mega,
Leonardo and Nano Every work only with the RC522 over SPI.

Planned: ACR122U, Proxmark3 Easy and Chameleon Ultra, directly on the computer.
