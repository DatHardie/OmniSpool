# Test status

What we have tried on real hardware. Everything not listed here is covered by automated tests
with simulated readers, tags and servers only, and counts as **not tested**. Reports with other
boards, readers and tags are welcome.

Our readers, all on Linux: NodeMCU Lolin V3 (ESP8266, CH340) and Raspberry Pi Pico, each with an RC522, an
ESP32 with a PN532 and the LCDWIKI ES3C40P with a CLRC663.
Dates are the last test. The latest rounds ran through the command line, which shares its functions
with the app.

## Functions

| Function | Works with | Last test | Not tested |
|---|---|---|---|
| Connect, flash the firmware | NodeMCU and Raspberry Pi Pico from the app and the command line, LCDWIKI ES3C40P from the command line, all on Linux | firmware 39 (Pico), 38 (NodeMCU), 2026-12-22 | firmware 39 on the NodeMCU, flashing on Windows and macOS, flashing other boards |
| Reader restarts during an action | reading a MIFARE Classic 1K: blank, OpenSpool, Bambu Lab clone | firmware 38, 2026-12-22 | during a write |
| Tag info, analysis, sector scan | MIFARE Classic 1K, Gen 2/CUID; NTAG213/215/216 clones, shown as no NXP original | firmware 38, 2026-12-22 | NTAG from NXP, 4K, Mini, other magic cards |
| OpenSpool: write, read, password | MIFARE Classic 1K: Gen 2/CUID, once a tag with a fixed UID; NTAG215, NTAG216 clones; NTAG213 clone with a brand of one character, more does not fit | firmware 39 (NTAG), 38 (Gen 2/CUID), 2026-12-22; fixed UID: firmware 12, 2026-12-04 | NTAG from NXP, 4K, 7-byte UIDs, reading with OpenSpool's ESPHome firmware |
| Lock permanently | Gen 2/CUID | firmware 20, 2026-12-12 | NTAG; the current version, which locks in another order |
| Spoolman: link, move, unlink, find | Spoolman 0.27.1 | 2026-12-12 | reverse proxy, HTTPS, login |
| Bambu Lab: read an original tag | one tag (PETG HF) | 2026-12-04 | the current version |
| Bambu Lab: clone, AMS check | Gen 2/CUID | firmware 38, 2026-12-22 | Gen 4, UFUID, FUID |
| Reset tag | Gen 2/CUID, also after an interrupted write; NTAG213/215/216 clones | firmware 39 (NTAG215), 38 (the others), 2026-12-22 | NTAG from NXP, Gen 1a, Gen 4, UFUID |
| Clone tag | one Gen 2/CUID tag as source and target | firmware 35, 2026-12-16 | two separate tags, NTAG, NFC-V |
| NFC-V tags | – | – | all |
| OpenPrintTag: write, read, protect | – | – | all, also reading tags written by others |
| Command line | the functions above | firmware 39, 2026-12-22 | |

## Boards and readers

| Board | What worked |
|---|---|
| Raspberry Pi Pico with RC522 | read, write and reset of two Gen 2/CUID tags (firmware 35, 2026-12-17); update to firmware 36 from the app (2026-12-18), to 37, 38 and 39 from the command line; NTAG213 clone (firmware 38) and NTAG215 clone (firmware 39): OpenSpool written and read, password set and removed, writing without it or with a wrong one refused, reset (2026-12-22) |
| ESP32 (two boards), ESP32-C3 | firmware starts and answers, no reader attached (firmware 24, 2026-12-14) |
| ESP32 with PN532 over I²C | NTAG216 clone on the command line: OpenSpool written, overwritten and read, tag password set, kept and removed, writing without the password or with a wrong one refused, reset (firmware 38 with the PN532 fix of 2026-12-22, 2026-12-22); the same with a Gen 2/CUID tag, a write refused by its access bits is reported (2026-12-22); not tested: SPI |
| LCDWIKI ES3C40P with CLRC663 over SPI | [below](#lcdwiki-es3c40p) |

No other board has been tried. No reader except the RC522 and the CLRC663 over SPI
and the PN532 over I²C has been tried.

### LCDWIKI ES3C40P

Firmware v1001 to v1019, 2026-12-19 to 2026-12-22, each part with the version that brought it; the later ones as
test builds that a script can tap. NTAG means clones. Until v1013, and for NTAG213, NTAG215 and
Bambu Lab in every version, the screens used the RC522 of another board through the PC.

| Function | What worked | Not tested |
|---|---|---|
| Display and touch | all characters in three sizes, both languages, off after 30 seconds, woken by a touch or a new tag, settings kept after a restart and an update | – |
| Connected to a PC | flashed from the command line, the general ESP32-S3 firmware refused, wrong reader settings refused, `busy` while a process runs | flashing from the app |
| CLRC663 over SPI | Gen 2/CUID tag and NTAG216 from the command line and on the display: OpenSpool written, overwritten and read, password set, kept and removed, writing without it or with a wrong one refused, reset | NFC-V, I²C, distance, 3.3 V and GND from the IIC connector (ours came from another board) |
| OpenSpool | Gen 2/CUID tag, NTAG213, NTAG215, NTAG216; data too large for the tag refused | permanent lock |
| OpenPrintTag | – | everything |
| Reset | Gen 2/CUID tag, also after a break in the middle of writing; NTAG213, NTAG215, NTAG216 | an NTAG right after a break |
| Bambu Lab | a clone read and its dump saved; clones from the collection and from an own scan on a Gen 2/CUID tag equal to the dump, also after a break; reset of a clone with and without its dump | an RC522 on the board itself, reading with the CLRC663, an original tag, Gen 4, FUID, UFUID |
| Wi-Fi | WPA2 and open, wrong password, lost network, no address | WPA3 |
| Spoolman | a real 0.27.1 over http: connected, spools listed. Simulated server: 1000 spools, login, link, move, unlink, errors, lost connections; https with an own authority, a self-signed certificate and a test authority added to the built-in list, wrong name and unknown authority refused | linking on a real server, https with a certificate of a public authority |
| Tag passwords | new, set, changed, removed; exported and imported in files another program wrote and read; missing and full card, new key; up to 40 sent over USB from the command line, declined, timed out | sending from the app, OpenPrintTag tags with a password, a break with a MIFARE Classic tag |
| Update over Wi-Fi | with a throwaway key and a server on the board itself: both slots, back after a crash and a hang, wrong signature, other board, damaged, cut off and stalled download, cancel, restart while it loads | a release on GitHub |
| Sounds | during a process, silent at a question and without a tag (simulated); 300 reads in 20 seconds without an error, with and without the sound | whether the speaker can be heard, a tag lifted while it is written |

## Computers

| System | What worked |
|---|---|
| Linux x86_64 | everything above |
| Windows 11 | build, all automated tests, passwords in the Credential Manager, connecting to a Pico (2026-12-16); reading an original Bambu tag with an earlier version |
| macOS, ARM | not tested |
