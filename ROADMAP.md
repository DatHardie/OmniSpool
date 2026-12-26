# Roadmap

What comes next; the order can change. What is done: [changelog](CHANGELOG.md). What is
tested on hardware: [test status](docs/test-status.md).

## Next: towards the first release

- **Hardware tests** of everything marked "not tested", above all NTAGs from NXP, MIFARE Classic 4K, the
  permanent lock, more magic cards, the other reader modules and boards, NFC-V tags other than the
  ICODE SLIX2, OpenPrintTag tags written by others, and reading our tags with OpenSpool's ESPHome firmware.
- **Builds and packages** of app and firmware for Windows, Linux and macOS, x86_64 and ARM64, built and tested
  automatically.
- **Tests of the user interface**: state of every control, every dialog, keyboard use, both languages.
- **Licenses**: the Espressif SDK in the ESP8266 firmware may be used "on ESPRESSIF SYSTEMS ESP8266 only". Clarify
  whether that fits the AGPL.

## More tags

- OpenSpool on MIFARE Ultralight EV1 and other Type 2 tags with enough memory
- OpenSpool on MIFARE Classic tags that another tool has formatted
- Bambu Lab clones onto Gen 3 and GDM cards, and resetting these cards
- OpenPrintTag: write protection on NFC-V tags other than ICODE SLIX2

## More hardware

- NFC-V with the ST25R3916
- Boards with an STM32, SAM3X8E, SAMD21, SAMD51 or nRF52840 chip, once it is clear whether the licenses of the
  chip makers' code allow shipping their firmware
- Seeed XIAO MG24 and LGT8F328P boards
- Readers connected over Bluetooth
- Readers without our firmware: ACR122U, ACR1552U, ACR1581U, Proxmark3 Easy, Chameleon Ultra

Candidates and requirements: [research](docs/research/readers-and-controllers.md).

## More functions

- Diagnostics: key test, save and compare dumps, range test, self-test of the reader chip
- Update the Bambu dumps from within the app
- Write back to Spoolman, connect other programs such as Home Assistant
- Command line: a lasting connection for front ends in other languages
- Updates over Wi-Fi for the Raspberry Pi Pico W
- Hardware buttons on the reader
- Cancel a running reader command
