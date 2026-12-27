# Test status

What we have tried on real hardware. Everything not listed here is covered by automated tests
with simulated readers, tags and servers only, and counts as **not tested**. Reports with other
boards, readers and tags are welcome.

We do not test every version on every board: [Boards and readers](#boards-and-readers) names the last
firmware tested on each. Tests ran on Linux unless [Computers](#computers) says otherwise. Dates are the last test. The latest rounds ran through the command line, which shares its functions
with the app.

## Functions

| Function | Works with | Last test | Not tested |
|---|---|---|---|
| Connect, flash the firmware | NodeMCU and Raspberry Pi Pico from the app and the command line, LCDWIKI ES3C40P from both, ESP32 from the command line, all on Linux | firmware 55 and v1044, 2026-12-27, from the command line (NodeMCU: 42); the Pico with a locked screen: 54; cancelled with Ctrl+C on the ESP32, flashed again: 52 | flashing on Windows and macOS, flashing other boards |
| Update by the running firmware, over USB | ESP32: installed at 921600 and 115200 baud; damaged, unfinished and wrong ones dropped; back to the old firmware after a crash | firmware 42, 2026-12-23 | ESP8266, the other ESP32 chips |
| Use over Wi-Fi | ESP32 and LCDWIKI ES3C40P: found in the network and by name behind a router, NTAG215 and NTAG216 clones written, read, protected and reset, own firmware file flashed; flashing cancelled with Ctrl+C (ES3C40P); connection lost while flashing or writing, USB in use meanwhile. ES3C40P: access password set, missing, wrong, removed | firmware 42 and v1023, 2026-12-23; v1029, 2026-12-24 | ESP8266, the other ESP32 chips, the search on Windows and macOS |
| Update over Wi-Fi | ESP32: networks with WPA2 and open, wrong password, missing network; installed from a server by address: newer, older and same version, complete image and only the app, with and without description, over redirects; file for another board or chip, damaged, cut off and stalled download, unknown size, cancel; back after a crash; **Forget network** clears the password. HTTPS: a file of another project found on GitHub, not installed | firmware 42, 2026-12-23 | ESP8266, the other ESP32 chips, a release of OmniSpool |
| Reader restarts during an action | reading a MIFARE Classic 1K: blank, OpenSpool, Bambu Lab clone; writing OpenSpool on an NTAG213 clone, after 1, 9, 18, 27 and 35 pages: reported, written again without a reset | reading: firmware 38, 2026-12-22; writing: firmware 44, 2026-12-24 | writing a MIFARE Classic |
| Tag info, analysis, sector scan | MIFARE Classic 1K, Gen 2/CUID; NTAG213/215/216 clones, shown as no NXP original | tag info and analysis: firmware 54 and v1042, 2026-12-26; sector scan: 45, on the Gen 2/CUID tag, 2026-12-25 | NTAG from NXP, 4K, Mini, other magic tags |
| OpenSpool: write, read, password | MIFARE Classic 1K: Gen 2/CUID, tags with a fixed UID; NTAG215, NTAG216 clones; NTAG213 clone with a brand of one character, more does not fit | Gen 2/CUID, NTAG213, NTAG215 and NTAG216 clones with and without a password, command line and app: firmware 54 and v1042, 2026-12-26; tags with a fixed UID: the same with firmware 55 and v1044, 2026-12-27; with the CLRC663 also a password set and removed 20 times without an error (v1043) | NTAG from NXP, 4K, 7-byte UIDs, reading with OpenSpool's ESPHome firmware |
| Lock permanently | Gen 2/CUID | firmware 20, 2026-12-12 | NTAG; the current version, which locks in another order |
| Spoolman: link, move, unlink, find | Spoolman 0.27.1: linked, moved, found and unlinked, an unknown spool refused; NTAG213 clone, NTAG216 clone and Gen 2/CUID tag linked and found. 0.26.1 refused as too old | 2026-12-24 | reverse proxy, HTTPS, login |
| Filament database: load SpoolmanDB from the web | in the window of the app: loaded, kept after a restart | 2026-12-25 | |
| Bambu Lab: read an original tag | one tag (PETG HF) | 2026-12-04 | the current version |
| Bambu Lab: clone, AMS check | Gen 2/CUID, with the RC522, the PN532 and the CLRC663; with the PN532 and the CLRC663 also a tag in use, with the CLRC663 over an older clone | empty tag, a second clone refused until the tag is reset: RC522 and PN532 with firmware 54, CLRC663 with v1042, 2026-12-26, command line; tag in use: PN532 with a test build of 48, CLRC663 with v1035, 2026-12-25, command line, with the CLRC663 also on the display | a tag in use with the RC522, Gen 4, UFUID, FUID |
| Reset tag | MIFARE Classic 1K with a fixed UID; Gen 2/CUID, also after an interrupted write and a Bambu Lab clone the AMS cannot overwrite; NTAG213/215/216 clones; ICODE SLIX2 without a password and with a saved one, also after an interrupted reset | fixed UID: 55 and v1044, 2026-12-27; Gen 2/CUID: 54 and v1042, after an interrupted write v1035; NTAG213 and NTAG216: 54, NTAG215: v1042, 2026-12-26; ICODE SLIX2: v1027, 2026-12-24, command line, app and display, without a password v1040, 2026-12-25, command line | NTAG from NXP, Gen 1a, Gen 4, UFUID |
| Clone tag | one Gen 2/CUID tag as source and target | firmware 35, 2026-12-16 | two separate tags, NTAG, NFC-V |
| Several tags on the reader | a Gen 2/CUID tag and an NTAG stacked on an RC522 compatible (chip version 82): every command that reads or writes a tag ends with "Several tags on the reader" | firmware 41, 2026-12-23; three of them again with 42, reading once more with 43 | other readers, tags side by side, swapping tags without a gap |
| NFC-V tags | two ICODE SLIX2 from NXP, one at a time, on a CLRC663: found, identified, NXP signature checked, read | v1027 (reader part as firmware 43), 2026-12-24; found and read: v1040, 2026-12-25 | other NFC-V tags, two at once or beside an NTAG, the PN5180, PN7150 and PN7160, cloning |
| OpenPrintTag: write, read, protect | ICODE SLIX2: written, changed and read; password set, kept and removed, a missing or wrong one refused | v1026, 2026-12-24, at the display and from the window of the app; password at the display: v1025; without a password v1040, 2026-12-25, from the command line | permanent lock, tags written by others, reading ours with other programs |
| TigerTag: write, read | NTAG213, NTAG215 and NTAG216 clones: own values and products written, overwritten, read and reset; writing over OpenSpool data only after the question. One certified TigerTag+ read, signature valid. TigerTag's sample program `parse_tigertag.py` read ours with every value right | NTAG213 and NTAG216: firmware 54, NTAG215: v1042, 2026-12-26, from the command line; in the app: 43 (the certified tag only there) | writing over a certified tag (only simulated), reading ours with apps and printers |
| Command line | flashing, OpenSpool, OpenPrintTag, TigerTag, Bambu Lab clone, reset | flashing, OpenSpool and reset: firmware 55 and v1044, 2026-12-27; TigerTag and Bambu Lab clone: 54 and v1042, 2026-12-26; OpenPrintTag: v1040, 2026-12-25 | the other functions with the current version |

## Boards and readers

| Board | Reader | Last tested firmware | What worked |
|---|---|---|---|
| Raspberry Pi Pico | RC522 over SPI | 55, 2026-12-27 | MIFARE Classic 1K with a fixed UID: the [release round](development.md#before-a-release) from the command line and the window of the app (55). Gen 2/CUID tag and NTAG213 clone: the same (54). MIFARE Classic 1K: OpenSpool written, read and reset 50 times (51) without an error. Gen 2/CUID tag: OpenSpool and Bambu Lab clones in random order, each written, read and reset 25 times (51) without an error. Found again after the RC522 lost its settings or dropped out (caused by a test build, 46). Gen 2/CUID tag: OpenSpool written and read, password set and removed, from the window of the app; from the command line also writing without the password or with a wrong one refused, reset, cloned from a Bambu Lab dump (44); NTAG215 clone: the same without the clone, and TigerTag; two stacked tags refused (43); NTAG213 clone (firmware 38, 2026-12-22) |
| LCDWIKI ES3C40P | CLRC663 over SPI | v1044, 2026-12-27: MIFARE Classic 1K; v1042: Gen 2/CUID, NTAG215; v1040: NFC-V; v1035: NTAG216 | [below](#lcdwiki-es3c40p) |
| ESP32 | PN532 over I²C | 55, 2026-12-27 | MIFARE Classic 1K with a fixed UID: the [release round](development.md#before-a-release) from the command line and the window of the app (55). Gen 2/CUID tag and NTAG216 clone: the same (54). MIFARE Classic 1K: OpenSpool written, read and reset 50 times (51) without an error. Gen 2/CUID tag: OpenSpool and Bambu Lab clones in random order, each written, read and reset 25 times (51) without an error. NTAG215 clone: the same with OpenSpool and TigerTag (51). Found again after the PN532 dropped out (caused by a test build, 51). Gen 2/CUID tag: found as magic, Bambu Lab clone on the empty tag and on an OpenSpool tag equal to the dump, reset. NTAG215 clone: OpenSpool written and read, password set and removed, from the window of the app. NTAG213 and NTAG215 clones (44): OpenSpool written, overwritten and read, password set and removed, writing without it or with a wrong one refused, reset; TigerTag written, read and reset; the OpenSpool part also with an NTAG216 clone and a Gen 2/CUID tag (firmware 38, 2026-12-22 and 23) |
| NodeMCU Lolin V3 (ESP8266, CH340) | RC522 over SPI | 42 (connect, flash); tags: 38, 2026-12-22 | Gen 2/CUID tag: OpenSpool with and without a password, Bambu Lab clone, reset, restarts while reading; NTAG213/215/216 clones (firmware 36, 2026-12-18) |
| ESP32 (two boards), ESP32-C3 | none | 24, 2026-12-14 | the firmware starts and answers |

No other board has been tried. No reader except the RC522 and the CLRC663 over SPI
and the PN532 over I²C has been tried.

### LCDWIKI ES3C40P

Firmware v1001 to v1044, 2026-12-19 to 2026-12-27, each part with the version that brought it; the later ones as
test builds that a script can tap. NTAG means clones. Until v1013, for NTAG213 and NTAG215 in
every version and for Bambu Lab until v1032, the screens used the reader of another board through the PC.

| Function | What worked | Not tested |
|---|---|---|
| Display and touch | all characters in three sizes, both languages, off after 30 seconds, woken by a touch or a new tag, settings kept after a restart and an update; lists scroll at 60 pictures per second (v1039, counted by a test build) | – |
| Connected to a PC | flashed from the command line, over USB and over Wi-Fi, and from the app over USB (v1030), settings kept; the general ESP32-S3 firmware refused, wrong reader settings refused, `busy` while a process runs | – |
| CLRC663 over SPI | Gen 2/CUID tag and NTAG216 from the command line and on the display: OpenSpool written, overwritten and read, password set, kept and removed, writing without it or with a wrong one refused, reset; Gen 2/CUID tag written full and reset 18 times without an error (v1033); MIFARE Classic 1K: OpenSpool written, read and reset 50 times without an error (v1039); Gen 2/CUID tag: OpenSpool and Bambu Lab clones in random order, each written, read and reset 25 times without an error (v1040); ICODE SLIX2 from the command line: OpenPrintTag written, read and reset 50 times without an error (v1040); Gen 2/CUID tag and NTAG215 clone: the [release round](development.md#before-a-release) from the command line and the window of the app (v1042); MIFARE Classic 1K with a fixed UID: the release round (v1044), OpenSpool with a password written and the password removed 20 times without an error (v1043) | I²C, distance, 3.3 V and GND from the IIC connector (ours came from another board) |
| OpenSpool | Gen 2/CUID tag, NTAG213, NTAG215, NTAG216; data too large for the tag refused | permanent lock |
| OpenPrintTag | an ICODE SLIX2 written from the form with a filament from the list, own values and spools from Spoolman; question declined; password (sent and random) set and removed; restarted four times while writing, the tag could be written again each time | permanent lock (only up to the question) |
| TigerTag | NTAG213 clone on the PN532 of another board: a product and own values written, tag reset; with the CLRC663: a product written on an NTAG216 clone, a certified TigerTag+ read | – |
| TigerTag products | all 174 files (33436 products) loaded over Wi-Fi in 4 min 40 s, a second look in 3 seconds; full card, failed write and lost network reported, the next try went on; power lost while a file is replaced, imitated with its files: the old one is used again (v1029) | – |
| Reset | Gen 2/CUID tag, also after a break in the middle of writing; NTAG213, NTAG215, NTAG216; ICODE SLIX2 without a password and with a saved one, also after a break in the middle of erasing; refused with an unknown password | an NTAG right after a break, a magic tag that claims another type |
| Bambu Lab | a clone read and its dump saved; clones from the collection and from an own scan on a Gen 2/CUID tag equal to the dump, also after a break; reset of a clone with and without its dump. With the CLRC663 (v1035), on the display and from the command line: a clone from the collection onto an OpenSpool tag and over an older clone, declined, reset | an RC522 or a PN532 on the board itself, saving a tag with the CLRC663, an original tag, Gen 4, FUID, UFUID |
| Wi-Fi | WPA2 and open, wrong password, lost network, no address | WPA3 |
| Spoolman | a real 0.27.1 over http: connected, spools listed, NTAG216 and Gen 2/CUID tag linked. Simulated server: 1000 spools, login, link, move, unlink, errors, lost connections; https with an own authority, a self-signed certificate and a test authority added to the built-in list, wrong name and unknown authority refused | moving and unlinking on a real server, https with a certificate of a public authority, the server sent from the PC |
| Tag passwords | new, set, changed, removed; exported and imported in files another program wrote and read; missing and full card, new key; up to 40 sent over USB from the command line, two from the app (v1030), declined, timed out | a break with a MIFARE Classic tag |
| Update over Wi-Fi | from a server on the board itself, into both slots: complete image and only the app, with and without description, redirects; not offered: older and same version; back after a crash; file for another board, damaged, cut off and stalled download, cancel (v1023) | a release on GitHub |
| Sounds | during a process, silent at a question and without a tag (simulated); 300 reads in 20 seconds without an error, with and without the sound | whether the speaker can be heard, a tag lifted while it is written |

## Computers

| System | What worked |
|---|---|
| Linux x86_64 | everything above |
| Windows 11 x86_64, MinGW | build, all automated tests, passwords in the Credential Manager, connecting to a Pico (2026-12-16); reading an original Bambu tag with an earlier version |
| Windows with MSVC, macOS, ARM | not tested |
