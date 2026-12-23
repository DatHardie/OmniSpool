# Hardware

A reader is a small microcontroller board with an RFID reader module, connected
to the computer over USB, ESP boards also
[over Wi-Fi](../getting-started.md#5-use-the-reader-over-wi-fi).

**Tested with tags so far:** ESP8266 NodeMCU and Raspberry Pi Pico with an RC522,
ESP32 with a PN532, LCDWIKI ES3C40P with a CLRC663. The
[test status](../test-status.md#boards-and-readers) names the last firmware tested on
each. The other boards are marked *(experimental)* in the sidebar: they build and
pass automated tests, but have not been tried with a reader yet. Reader modules
other than the RC522 carry the mark, too: they are not or only partly tested.
Reports are welcome.

**Without a PC:** the [LCDWIKI ES3C40P](lcdwiki-es3c40p.md) has a touch display and
writes tags by itself.

## Boards

| Boards | Page |
|---|---|
| ESP8266 (NodeMCU, D1 mini) and ESP32, -S2, -S3, -C3, -C5, -C6, -H2, -P4, -S31 | [ESP8266 and ESP32](esp.md) |
| LCDWIKI ES3C40P, ESP32-S3 with a touch display | [Reader with a display](lcdwiki-es3c40p.md) |
| Raspberry Pi Pico, Pico W, Pico 2, Pico 2 W | [Raspberry Pi Pico](raspberry-pi-pico.md) |
| Arduino Uno, Nano, Mega 2560, Leonardo, Nano Every, Uno R4 ¹ | [Arduino](arduino.md) |
| Adafruit Feather, QT Py, ItsyBitsy, Metro; Seeed XIAO; Arduino MKR WiFi 1010, Nano 33 IoT, Due; WeAct Black Pill ¹ | [Maker boards](maker-boards.md) |
| BTT EBB, FYSETC H36, LDO Nitehawk-SB, Mellow SB2040 and SHT36, MKS THR ¹ | [Toolhead boards](toolhead-boards.md) |

¹ The licenses do not allow us to ship the firmware for the Uno R4 and the boards
with an STM32 chip. [Build it yourself](../building.md#boards-without-a-shipped-image).

## Reader modules

| Reader | Bus | Extra wires | Supply | MIFARE Classic | NTAG | Magic cards | NFC-V |
|---|---|---|---|---|---|---|---|
| RC522 | SPI, I²C | RST | 3.3 V | ✅ | ✅ | ✅ | ❌ |
| M5Stack RFID2 | I²C | – | 5 V | ☑️ | ☑️ | ☑️ | ❌ |
| PN532 | SPI, I²C | – | 3.3–5 V | ✅ | ✅ | not yet | ❌ |
| CLRC663 | SPI, I²C | – | 3.3 V or 5 V, see the module | ✅ | ✅ | not yet | ✅ |
| MFRC630, MFRC631 | SPI, I²C | – | 5 V | ☑️ | ☑️ | not yet | ❌ |
| PN5180 | SPI | BUSY, RST | 5 V and 3.3 V | ☑️ | ☑️ | not yet | ☑️ |
| PN7150, PN7160 | I²C, PN7160 also SPI | IRQ, VEN | 3.3 V, RF part up to 5 V | ☑️ | ☑️ | ❌ | ☑️ |
| ST25R3916 | SPI, I²C | IRQ (optional) | 5 V | ☑️ | ☑️ | not yet | ⏳ |

✅ tested on hardware (RC522 and CLRC663 over SPI, PN532 over I²C; NTAG: clones; NFC-V: ICODE SLIX2) · ☑️ implemented, not tested · ❌ not possible · ⏳ planned

Wiring and switch positions: [Reader modules](readers.md). The Uno, Nano, Mega,
Leonardo and Nano Every work only with the RC522 over SPI.

Planned: ACR122U, Proxmark3 Easy and Chameleon Ultra, directly on the computer.
