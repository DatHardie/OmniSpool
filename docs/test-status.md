# Test status

What we have tried on real hardware. Everything not listed here is covered by automated tests
with simulated readers, tags and servers only, and counts as **not tested**. Reports with other
boards, readers and tags are welcome.

Our readers: NodeMCU Lolin V3 (ESP8266, CH340) and Raspberry Pi Pico, each with an RC522, on Linux.
Dates are the last test. The latest rounds ran through the command line, which shares its functions
with the app.

## Functions

| Function | Works with | Last test | Not tested |
|---|---|---|---|
| Connect, flash the firmware | NodeMCU, Linux; Raspberry Pi Pico, Linux (from the app and the command line) | firmware 38, 2026-12-19 | flashing on Windows and macOS, flashing other boards |
| Reader restarts during an action | reading a MIFARE Classic 1K: blank, OpenSpool, Bambu Lab clone | firmware 38, 2026-12-19 | during a write |
| Tag info, analysis, sector scan | MIFARE Classic 1K, Gen 2/CUID; NTAG213/215/216 clones, shown as no NXP original | firmware 36, 2026-12-18 | NTAG from NXP, 4K, Mini, other magic cards |
| OpenSpool: write, read, password | MIFARE Classic 1K, Gen 2/CUID; NTAG215, NTAG216 clones | firmware 36, 2026-12-18 | NTAG from NXP, NTAG213 (the app's data does not fit, it refuses), 4K, 7-byte UIDs, reading with OpenSpool's ESPHome firmware |
| Lock permanently | Gen 2/CUID | firmware 20, 2026-12-12 | the current version, which locks in another order |
| Spoolman: link, move, unlink, find | Spoolman 0.27.1 | 2026-12-12 | reverse proxy, HTTPS, login |
| Bambu Lab: read an original tag | one tag (PETG HF) | 2026-12-04 | the current version |
| Bambu Lab: clone, AMS check | Gen 2/CUID | firmware 38, 2026-12-19 | Gen 4, UFUID, FUID |
| Reset tag | Gen 2/CUID, also after an interrupted write | firmware 35, 2026-12-16 | NTAG, Gen 1a, Gen 4, UFUID |
| Clone tag | one Gen 2/CUID tag as source and target | firmware 35, 2026-12-16 | two separate tags, NTAG, NFC-V |
| NFC-V tags | – | – | all |
| OpenPrintTag: write, read, protect | – | – | all, also reading tags written by others and the display of the LCDWIKI ES3C40P |
| Command line | the functions above | firmware 36, 2026-12-18 | |

## Boards and readers

| Board | What worked |
|---|---|
| Raspberry Pi Pico with RC522 | read, write and reset of two Gen 2/CUID tags (firmware 35, 2026-12-17); update to firmware 36 from the app on Linux (2026-12-18); update to firmware 37 and 38 from the command line, hardware test with an NTAG213 clone (2026-12-19) |
| ESP32 (two boards), ESP32-C3 | firmware starts and answers, no reader attached (firmware 24, 2026-12-14) |
| ESP32 with PN532 over I²C | NTAG216 clone on the command line: OpenSpool written, overwritten and read, tag password set, kept and removed, writing without the password or with a wrong one refused, reset (firmware 38 with the PN532 fix of 2026-12-22, 2026-12-22); the same with a Gen 2/CUID tag, a write refused by its access bits is reported (2026-12-22); not tested: SPI |
| LCDWIKI ES3C40P | firmware v1001 flashed from the command line, answers, reader settings accepted and refused as specified, general ESP32-S3 firmware refused (2026-12-19); firmware v1002: test screen, touch under the finger, 30 `reader info` while tapping, display off after 3 minutes and woken by a touch that is not passed on (2026-12-19); firmware v1003: all characters of the screen font in 14, 18 and 22 px, English and German switched on the screen and kept after a restart, display off after 30 seconds, 80 `reader info` while tapping, switching pages and languages (2026-12-20); firmware v1004: the screens with the RC522 of another board connected through the PC: OpenSpool data shown, reset of a Gen 2/CUID tag and an NTAG213, also after a break in the middle of writing, `busy` for the PC during a process, display off after 30 seconds and woken by a touch or a new tag (2026-12-22); firmware v1005, in the same way: OpenSpool written to a Gen 2/CUID tag and an NTAG213 and read on the command line, data too large for the tag refused, not tested: permanent lock (2026-12-22); firmware v1008: Wi-Fi with a test access point (WPA2 and open), wrong password, lost network, no address from DHCP, not tested: WPA3 (2026-12-22); firmware v1009: the Bambu Lab dumps of the app on a microSD card, a Bambu Lab clone read, its dump saved and the clone reset with a dump from the card, Wi-Fi and Spoolman server saved and used after a restart; with a simulated Spoolman server: lists of up to 1000 spools, login, link, move and unlink a tag, server errors and lost connections, modes turned off and kept after a restart, not tested: a real Spoolman server, an original Bambu Lab tag (2026-12-22); firmware v1010 with a simulated HTTPS server: own authority, intermediate certificate, self-signed certificate on the card, authority of the built-in list (extended by a test authority), cross-signed root, unknown authority, wrong name, wrong port, lost connections and a slow server, not tested: a server on the internet (2026-12-22); firmware v1011 with the RC522 of another board: clones from the collection and from an own scan on a Gen 2/CUID tag compared with the dump, a break in the middle of writing and the reset after it, reset of a clone without its dump, not tested: Gen 4, FUID, UFUID (2026-12-22); saved settings kept by an update from the command line (2026-12-22); firmware v1013: tag passwords imported and exported in files that another program wrote and read, wrong export password, file for a computer, too many passwords, missing and full card, new key, kept after a restart; Wi-Fi of a home router; a real Spoolman 0.27.1 over http: connected, 32 spools listed, not tested: linking tags there (2026-12-22); test build of firmware v1014 with a CLRC663 of its own over SPI and a Gen 2/CUID tag: 3800 blocks read in a minute without an error, on the command line OpenSpool written, overwritten and read, tag password set, kept and removed, writing without the password or with a wrong one refused, reset, all 64 blocks as before; on the display new random passwords created, set, changed, exported and used by the command line, removing the protection asks, missing card, restart, reset; the same with an NTAG215 clone on the RC522 of another board, also with a break in the middle of writing and a lost answer to the new password; not tested: a break with a MIFARE Classic tag (2026-12-22); the same steps with an NTAG216 clone on its CLRC663, on the command line and on the display; not tested: NFC-V with the CLRC663, I²C (2026-12-22); test build of firmware v1015: up to 40 tag passwords sent over USB from the command line, saved, declined, no answer within 60 seconds, withdrawn, without a card, too many; a tag protected on the PC reset on the display with a password received this way; not tested: sending from the app, OpenPrintTag tags with a password (2026-12-22); test build of firmware v1016 with a throwaway key and a server on the device itself: update into both slots, back to the version before after a crash and a hang, wrong signature, other board, damaged, cut off and stalled download, cancel, restart while it loads; not tested: a release on GitHub (2026-12-22); test build of firmware v1017: tones started for a question and for success, none for commands from the PC, settings kept after a restart (2026-12-22); test build of firmware v1018: the sound during a process on an NTAG216 clone, silent at the question, after an answer without the tag and with the tag back after 4.5 seconds or not at all (simulated), 300 reads in 20 seconds without an error with and without the sound; not tested: whether the speaker can be heard (2026-12-22) |

No other board has been tried. No reader except the RC522 and the CLRC663 over SPI
and the PN532 over I²C has been tried.

## Computers

| System | What worked |
|---|---|
| Linux x86_64 | everything above |
| Windows 11 | build, all automated tests, passwords in the Credential Manager, connecting to a Pico (2026-12-16); reading an original Bambu tag with an earlier version |
| macOS, ARM | not tested |
