# Test status

What works on real hardware. Everything else has only passed automated tests with simulated
devices and counts as **not tested**. Reports are welcome.

## Boards and readers

| Board | Reader | Last test |
|---|---|---|
| Raspberry Pi Pico | RC522 over SPI | firmware 63, 2026-12-28 |
| ESP32 | PN532 over I²C | firmware 62, 2026-12-28 |
| LCDWIKI ES3C40P (ESP32-S3) | CLRC663 over SPI | firmware 1058, 2026-12-29 |
| Arduino Nano | RC522 over SPI | firmware 63, 2026-12-28 |
| NodeMCU (ESP8266) | RC522 over SPI | firmware 38, 2026-12-22 |

## Functions

| Function | Works with |
|---|---|
| OpenSpool, also with a password | MIFARE Classic 1K, Gen 2/CUID, NTAG |
| OpenPrintTag, also with a password | ICODE SLIX2 |
| TigerTag | NTAG; a certified TigerTag+ read |
| Bambu Lab | Gen 2/CUID; an original tag read |
| Spoolman | version 0.27.1 |
| Analysis | all tags above |
| Reset | all but the TigerTag+ and the original |
| Clone a tag, sector scan | Gen 2/CUID |
| Permanent lock | Gen 2/CUID, with an early version |
| Wi-Fi, also for updates | ESP32, LCDWIKI ES3C40P |
| Databases from the web and from the app | LCDWIKI ES3C40P |
| Flashing | all boards above, on Linux |

NTAG means clones of NTAG213, NTAG215 and NTAG216.

**Not tested:**

- **Tags we do not have**: NTAG from NXP, MIFARE Classic 4K and Mini, magic tags other than Gen 2/CUID, NFC-V tags
  other than the ICODE SLIX2
- **In the app**: writing OpenPrintTag, TigerTag and Bambu Lab clones, linking a spool, sector scan, clone a tag; they
  were tested with `omnispool-cli` or on the display
- **Other programs**: our tags in OpenSpool's ESPHome firmware and in the apps and printers for TigerTag and
  OpenPrintTag; OpenPrintTag tags written by others
- **Permanent lock** with the current version
- **Clone a tag** onto a second tag, NTAG and NFC-V
- **A tag that slips off** and is put back
- **Spoolman** with HTTPS or a login; writing the tag of a spool, weighing and emptying a spool
- **Wi-Fi** on the ESP8266 and other ESP32 chips
- **Flashing** other boards, and from Windows or macOS

### LCDWIKI ES3C40P

From its screens, OpenSpool, OpenPrintTag, TigerTag, Bambu Lab clones, reset and Spoolman work, and so do the
microSD card, Wi-Fi and updates. Not tested: permanent lock, reading an original Bambu Lab tag, microSD cards
over 32 GB, WPA3, whether the speaker can be heard.

## Computers

| System | Result |
|---|---|
| Linux x86_64 | everything above |
| Windows 11 x86_64, MinGW | builds, passes the automated tests and connects to a Pico, with an early version |
| Windows with MSVC, macOS, ARM | not tested |
