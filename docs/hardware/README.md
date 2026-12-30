# Hardware

A reader is a small microcontroller board with an RFID reader module, connected
to the computer over USB, ESP boards also
[over Wi-Fi](../getting-started.md#5-use-the-reader-over-wi-fi).

The [test status](../test-status.md#boards-and-readers) names the boards and readers
tested with tags so far. The other boards are marked *(experimental)* in the list on the reader page: they build and
pass automated tests, but have not been tried with a reader yet. Untested reader modules
carry the mark, too. Reports are welcome.

**Without a PC:** the [LCDWIKI ES3C40P](lcdwiki-es3c40p.md) has a touch display and
writes tags by itself.

## Boards

- [ESP8266 and ESP32](esp.md): ESP8266 (NodeMCU, D1 mini), ESP32, -S2, -S3, -C3, -C5, -C6, -H2, -P4 and -S31
- [LCDWIKI ES3C40P](lcdwiki-es3c40p.md): an ESP32-S3 with a touch display
- [Raspberry Pi Pico](raspberry-pi-pico.md): Pico, Pico W, Pico 2 and Pico 2 W
- [Arduino](arduino.md): Uno, Nano, Mega 2560, Leonardo, Nano Every and Uno R4. The licenses do not allow us to
  ship the firmware for the Uno R4, [build it yourself](../building.md#boards-without-a-shipped-image).
- [Toolhead boards](toolhead-boards.md) with an RP2040: BTT EBB SB2209 USB, LDO Nitehawk-SB V1, Mellow Fly SB2040
  and SHT36 V3, MKS THR

## Reader modules

| Reader | MIFARE Classic | NTAG | Magic tags | NFC-V |
|---|---|---|---|---|
| RC522 | ✅ | ✅ | ✅ | ❌ |
| PN532 | ✅ | ✅ | ✅ | ❌ |
| CLRC663 | ✅ | ✅ | ✅ | ✅ |
| M5Stack RFID2 | ☑️ | ☑️ | ☑️ | ❌ |
| MFRC630, MFRC631 | ☑️ | ☑️ | ☑️ | ❌ |
| PN5180 | ☑️ | ☑️ | ⏳ | ☑️ |
| PN7150, PN7160 | ☑️ | ☑️ | ❌ | ☑️ |
| ST25R3916 | ☑️ | ☑️ | ⏳ | ⏳ |

✅ [tested on hardware](../test-status.md#boards-and-readers) · ☑️ implemented, not tested · ❌ not possible · ⏳ planned

Magic tags with the PN5180 and the ST25R3916 are switched off until someone has tested them.

Wiring, supply and switch positions: [Reader modules](readers.md). The Uno, Nano, Mega,
Leonardo and Nano Every work only with the RC522 over SPI.

Planned: [roadmap](../../ROADMAP.md#more-hardware).
