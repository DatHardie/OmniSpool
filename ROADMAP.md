# Roadmap

What comes next; the order can change. What is done: [changelog](CHANGELOG.md). What is
tested on hardware: [test status](docs/test-status.md).

## Next: towards the first release

- **Hardware tests** of everything marked "not tested", above all NTAGs from NXP, MIFARE Classic 4K, the
  permanent lock, more magic cards, the other reader modules and boards, NFC-V and OpenPrintTag
  tags, and reading our tags with OpenSpool's ESPHome firmware.
- **Builds and packages** of app and firmware for Windows, Linux and macOS, x86_64 and ARM64, built and tested
  automatically.
- **Test suite in two levels**: required tests during development; before every release also the
  optional ones with real readers, all tag types and a Spoolman server.
- **Tests of the user interface**: state of every control, every dialog, keyboard use, both languages.
- **English comments** in all source files.

## More tags

- OpenSpool on MIFARE Ultralight EV1 and other Type 2 tags with enough memory
- OpenSpool on MIFARE Classic tags that another tool has formatted
- Bambu Lab clones onto Gen 3 and GDM cards, and resetting these cards
- OpenPrintTag: write protection on NFC-V tags other than ICODE SLIX2

## More hardware

- NFC-V with the ST25R3916
- Seeed XIAO MG24 and LGT8F328P boards
- Readers without our firmware: ACR122U, ACR1552U, ACR1581U, Proxmark3 Easy, Chameleon Ultra

Candidates and requirements: [research](docs/research/readers-and-controllers.md).

## More functions

- Diagnostics: key test, save and compare dumps, range test, self-test of the reader chip
- Update the filament database and the Bambu dumps from within the app
- Write back to Spoolman, connect other programs such as Home Assistant
- Command line: a lasting connection for front ends in other languages
- Updates of ESP32 and ESP8266 boards over Wi-Fi from the GitHub releases; the firmware can do it, a signing
  key and releases are missing
- Updates over Wi-Fi for the Arduino MKR WiFi 1010 and Nano 33 IoT (more libraries) and the Raspberry Pi Pico W
- Hardware buttons on the reader
