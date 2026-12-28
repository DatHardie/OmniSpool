# Test status

What works on real hardware. Everything else has only passed automated tests with simulated
devices and counts as **not tested**. Reports are welcome.

## Boards and readers

| Board | Reader | Last test |
|---|---|---|
| Raspberry Pi Pico | RC522 over SPI | firmware 62, 2026-12-28 |
| ESP32 | PN532 over I²C | firmware 62, 2026-12-28 |
| LCDWIKI ES3C40P (ESP32-S3) | CLRC663 over SPI | firmware 1052, 2026-12-28 |
| NodeMCU (ESP8266) | RC522 over SPI | firmware 38, 2026-12-22 |

## Functions

| Function | Works with | Not tested |
|---|---|---|
| OpenSpool, also with a password | MIFARE Classic 1K, Gen 2/CUID, clones of NTAG213, NTAG215 and NTAG216 | reading with OpenSpool's ESPHome firmware |
| OpenPrintTag, also with a password | ICODE SLIX2 | tags written by others, reading ours with other programs |
| TigerTag | clones of NTAG213, NTAG215 and NTAG216; a certified TigerTag+ read | reading ours with apps and printers |
| Bambu Lab | an original tag read, clones on Gen 2/CUID | clones on Gen 4, UFUID and FUID |
| Spoolman | version 0.27.1 | HTTPS, login |
| Analysis | all tags above | |
| Reset | MIFARE Classic 1K, Gen 2/CUID, NTAG clones, ICODE SLIX2 | |
| Tag slips off and is put back | – | on real readers |
| Clone a tag, sector scan | Gen 2/CUID | cloning onto a second tag, cloning NTAG and NFC-V |
| Permanent lock | Gen 2/CUID, with an early version | the current version, all other tags |
| Wi-Fi, also for updates | ESP32, LCDWIKI ES3C40P | ESP8266, other ESP32 chips |
| Flashing | all boards above, on Linux | other boards, Windows, macOS |

**Tags we do not have:** NTAG from NXP, MIFARE Classic 4K and Mini, magic tags other than Gen 2/CUID, NFC-V
other than ICODE SLIX2.

### LCDWIKI ES3C40P

From its screens, OpenSpool, OpenPrintTag, TigerTag, Bambu Lab clones, reset and Spoolman work, and so do the
microSD card, Wi-Fi and updates. Not tested: permanent lock, reading an original Bambu Lab tag, WPA3, whether
the speaker can be heard.

## Computers

| System | Result |
|---|---|
| Linux x86_64 | everything above |
| Windows 11 x86_64, MinGW | builds, passes the automated tests, connects to a Pico |
| Windows with MSVC, macOS, ARM | not tested |
