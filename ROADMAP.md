# OmniSpool roadmap

What is done and what comes next. The order of the open items is the
agreed order; it can change. Every item follows [CONTRIBUTING.md](CONTRIBUTING.md).

## Done (0.0.1)

"Tested" means run by us on an AZ-Delivery NodeMCU Lolin V3 (ESP8266MOD 12-F,
CH340) with an RC522 (until 2026-12-12 wrongly called a D1 mini here); everything else is
covered by automated tests against a simulated reader or server only.

- **Tab-based GUI**: sidebar with the reader configuration (grows with
  longer translations instead of cutting text), tabs Spoolman,
  OpenSpool, OpenPrintTag, Bambu Lab, Diagnostics, shared log. English UI
  with German translation. Parts that do not work yet are shown as
  "(planned)". The status bar shows the running action of every tab
  with its progress and, for multi-step actions, the current step
  (2026-12-11). The microcontroller is picked by chip maker and chip or
  found by board name; after connecting, the sidebar follows the chip the
  reader reports (2026-12-11, automated tests).
- **Missing firmware is named** (2026-12-16): without a shipped firmware for
  the board, app and `firmware flash` say which files are missing instead of
  only opening a file dialog. Automated tests. Windows faults in the tests
  fixed (text mode, removing an open file, builds without libsodium, the
  offscreen plugin after `windeployqt`); tested in Windows 11.
- **Check out and build** (2026-12-16): a clone, CMake, Qt and a compiler are
  enough. The firmware of 33 boards is in `firmware/images`, CMake downloads
  QtKeychain and libsodium if they are not installed, the Windows build runs
  `windeployqt`. A failed download no longer stops CMake. Tested on Linux
  x86_64 and in a Windows 11 virtual machine; macOS and MSVC **not tested**.
- **Clone tag** (2026-12-16, CLI level 12): *Diagnostics → Tools* and
  `tag clone` copy a MIFARE Classic, NTAG21x or NFC-V tag onto one of the
  same kind, with the UID on magic 1K tags; writes only what differs, reads
  back and compares. Tested with simulated tags (valid and unsuitable
  sources and targets, stopped after every sector) and in rp2040js with the
  emulated RC522, PN5180 and PN7150, also with the tag taken away at points
  across the whole write. Tested on one NodeMCU v3 with RC522 and one Gen
  2/CUID tag (2026-12-16; the change of tags faked by a relay that blanked
  the tag and gave it another UID): OpenSpool and Bambu data cloned with the
  UID and equal block by block, stopped after six writes and continued,
  refusals without a write. **Not tested** on hardware: changing two tags by
  hand, a tag without magic features, other magic tags, NTAG, NFC-V.
- **Review of all write paths** (firmware 30, 2026-12-15): a permanent lock
  of MIFARE Classic tags starts only after data and directory are written
  and checked; a first formatting that stopped half way can be continued;
  key B of every sector is checked before the first write;
  passwords show their PACK, which MIFARE Classic needs; Gen 1a, UFUID and
  Gen 4 writes check the UID again after the question; reset and sector
  scan go through the write check; the sidebar and the raw console wait for
  a running task; `openspool write` keeps the protection by default
  (CLI). Firmware 30 refuses page and block numbers above 255 and an empty
  or `null` `uid`. Tested on one NodeMCU v3 with RC522 and one Gen 2/CUID
  tag (2026-12-15): number limits, password with 12 and 8 digits, keep and
  remove it, writing without or with a wrong password (refused, content
  unchanged), first formatting, unprotect and reset stopped between two
  write commands and continued, Bambu clone, `tst_hardware` 8 passed, 3
  skipped (no NTAG). **Not tested** on hardware: permanent lock, NTAG, a
  foreign MAD key, the UID check on Gen 1a, UFUID and Gen 4 tags.
- **Protocol 16** (firmware 32, 2026-12-15), the level meant for the first
  release: every command that writes needs the `uid`, replies are `ok` or
  `error`, errors name block or page, `tag_lost` instead of a misleading
  code when reading or writing, `locked` also when a password cannot be
  removed. The reader names its slots, chips and data limit itself. Older
  firmware was never released: the app and the CLI only offer the update.
  Tested in rp2040js with an emulated RC522, MIFARE Classic 1K and
  NTAG213/215/216: 109 checks, among them reading and writing with the tag
  taken away after each frame, and the CLI with all three NTAG types, also
  locking them. Tested on one NodeMCU v3 with RC522 and one Gen 2/CUID tag
  (2026-12-15): firmware 31 refused and updated, commands without, with a
  malformed and with another `uid` (content unchanged), sector scan,
  OpenSpool with and without password, Bambu clone, `tst_hardware` 8
  passed, 3 skipped (no NTAG). **Not tested** on hardware: NTAG, permanent
  lock, a tag taken away during a command.
- **CLI level 10** (2026-12-15), the level meant for the first release:
  commands grouped by what they work on (`classic scan`, `type2 details`,
  `reader info`, `reader send`), the same `tag` object in every result,
  `null` for what is not known, the same code and exit code for the same
  situation. `--uid` guards every command that reads a tag, `--wait` sets
  how long to wait for one, and an option a command does not use is refused.
  After the first write command the exit code is never "nothing written".
  Fixed on the way (app and CLI): a long write that stopped after its first
  part reported "no tag" or "another tag"; a first MIFARE Classic format
  that stopped half way could not be continued on tags that refuse writing
  with a readable key B. Tested in rp2040js with the CLI: every tag command
  with NTAG213/215/216 and MIFARE Classic 1K, the tag taken away at 338
  points of reading, writing, locking, scan, reset and clone, and stopped
  MIFARE Classic writes run again. Tested on one NodeMCU v3 with RC522 and
  one Gen 2/CUID tag (2026-12-15): every tag command with `--uid` of another
  tag (content unchanged), sector scan, OpenSpool with and without password,
  Bambu clone, two writes and a reset stopped between two commands and
  continued, `firmware flash`, `tst_hardware` 8 passed, 3 skipped (no NTAG).
  **Not tested** on hardware: NTAG, permanent lock, `--wait` without a tag,
  a tag taken away during a command.
- **NFC-V with the PN7150, PN7160 and PN7161** (firmware 35, 2026-12-16,
  experimental): the functions below also with these reader chips. Tested
  with an NCI model in `tst_pn71xx` and in rp2040js with an emulated PN7150
  (I²C) and PN7160 (SPI), also with the tag taken away while writing and
  reading; **not tested** on hardware. To be checked on a module: whether
  reading with the option bit works (the chip has a special mode for it,
  UM10936 6.4.3; without the lock status the app writes no block), whether
  colliding answers arrive as damaged frames and whether two tags are both
  listed. MFRC522 on the NodeMCU with firmware 35 as before (2026-12-16:
  same checks as with firmware 34, `tst_hardware` 9 passed, 3 skipped
  without NTAG).
- **NFC-V with the CLRC663** (firmware 34, 2026-12-16, experimental): the
  functions below also with this reader chip, not with the MFRC630 and
  MFRC631. Tested with a register model in `tst_clrc663` and in rp2040js
  with an emulated CLRC663, also with the tag taken away while writing and
  reading; **not tested** on hardware. To be checked on a module: the
  field with TxClkMode 001 (data sheet Tables 30 and 288 disagree;
  otherwise DrvMode 8Fh) and whether the CRC bytes reach the FIFO. MFRC522
  on the NodeMCU with firmware 34 as before (2026-12-16: `firmware flash`,
  OpenSpool with and without password, Bambu clone, three interrupted
  writes continued, `tst_hardware` 9 passed, 3 skipped without NTAG).
- **NFC-V tags** (ISO 15693; firmware 33, protocol 17, CLI level 11,
  2026-12-15, experimental) with a PN5180: tag info and analysis show chip,
  memory, locked blocks and content (NDEF, OpenPrintTag recognized only);
  *Diagnostics → Tools* and `type5 write` write one block after the write
  check and read it back, no lock or password commands. Other modes refuse
  these tags with a reason; Spoolman links work with their UID. Tested with
  tag models of ICODE SLIX2 and ST25DVxxKC, and in rp2040js with an emulated
  PN5180: the firmware commands with valid and invalid values and the CLI,
  also with the tag taken away at every frame of a write and at 25 points
  of reading. **Not tested** on hardware with an NFC-V tag. MFRC522 on the
  NodeMCU with firmware 33 as before (2026-12-15: `firmware flash`, every
  tag command with `--uid` of another tag, sector scan, OpenSpool with and
  without password, Bambu clone read back, two writes and a reset stopped
  and continued; the `type5` commands end with `not_supported`; 2026-12-16:
  `tst_hardware` 9 passed, 3 skipped without NTAG).
- **Review of firmware and reader drivers** (firmware 31, 2026-12-15):
  `scan` no longer loses the first try as key A after every sector (with
  different keys A and B it missed sectors), knows the 5 sectors of a
  MIFARE Mini and reports a lost tag; a tag swapped during `mfcread`,
  `mfcwrite` or `scan` ends the command (`tag_lost`) instead of being
  written. Uno, Nano, Mega, Nano Every and Due no longer pause between
  reads of their small receive buffers. STM32 boards with shared pins give
  them back to SPI. ST25R3916: send time by the clock, collisions with the
  IRQ line; CLRC663: collisions with an early error interrupt; PN532:
  timeouts above 100 ms, repeated address; PN7160: restart of the chip.
  The chip models now have timers, answer times and several tags; of 116
  faults built into the drivers the tests miss 4, which change nothing.
  Emulators with an RC522 model: the `scan` and swap cases (rp2040js);
  Uno image at 115200 baud (avr8js 0.21.1), six commands at 21 start times
  each: firmware 30 answered none of the writes of 181 and 296 characters,
  firmware 31 all. One NodeMCU v3 with RC522 and one Gen 2/CUID tag
  (2026-12-15): `scan` reports key A for 15 sectors instead of 1,
  OpenSpool, password, Bambu clone, `tst_hardware` 8 passed, 3 skipped (no
  NTAG). **Not tested** on hardware: all other reader chips and boards.
- **Review of flashing, connection and data tools** (2026-12-15): UF2 and
  DFU boards no longer reset or reopen another device on the selected port,
  nor use the boot loader drive of another board; the flash question is
  asked again if the reader reports another board meanwhile; Due, Leonardo
  and Nano Every get arguments that the shipped bossac and avrdude accept.
  The reader check is made up for after a running action, the reader setting
  is sent again after a restart of the reader, and replies without `id` no
  longer end a command (protocol 3 and newer). A `ready` behind the
  ESP8266's boot output is recognized; before, the app missed every restart
  of the board. The data parsers and the app's refresh refuse an empty
  result instead of replacing the data. Automated tests; on one NodeMCU v3
  (2026-12-15): connection part (board reset through RTS), flashing, a Pico
  and a Black Pill flash leave the reader on the selected port alone,
  OpenSpool, Bambu clone, `tst_hardware` as before. Flashing the other
  boards: only the real tools without a board, **not tested** on hardware.
- **Check before writing**: every mode that writes runs the read-only tag
  analysis first and refuses a tag it cannot write without sending a write
  command, with the reason and a hint to *Diagnostics → Tools → Reset tag*.
  The hint is a link that starts the reset of that tag (or the analysis if
  no reset is possible). Writing needs firmware 12. Tested (firmware 14,
  2026-12-10): on one tag the link started the reset, which completed; on
  one MIFARE Classic 1K the check passed and the OpenSpool data was written
  and read back. Other cases are not tested on hardware.
- **Reader check** after connecting (ping if the reader does not announce
  itself), warning for old firmware. Tested (firmware 11, 2026-12-03).
  Until the reader has identified itself, actions say so instead of asking
  for firmware 12 (found on hardware 2026-12-11); automated tests only.
- **Reader protocol 3** (firmware 11): request ids, error codes, capability
  lists (commands, RF front ends, line length, encodings, events),
  progress events after `subscribe`, and reserved names and draft shapes
  for every planned command, so the items below can be added without
  breaking older apps or firmware ([PROTOCOL.md](firmware/PROTOCOL.md)).
  Tested (firmware 11, 2026-12-03).
- **Reader protocol 4** (firmware 12): `select` identifies the tag (UID,
  ATQA, SAK, ATS, GET_VERSION) and probes for magic card features;
  `mfcread`/`mfcwrite` for MIFARE Classic blocks; `raw` ISO 14443-A frames
  (short frames, without CRC) and `field`; `readers[].raw` capability.
  NTAG21x of other vendors are accepted. Tested (firmware 12, 2026-12-04):
  capability lists, argument checks of all four new commands, `field`,
  `select`, and `mfcread`/`mfcwrite` through OpenSpool on a blank MIFARE
  Classic 1K. Not tested: `raw` frames, magic cards, NTAG.
- **Tag detection and tag matrix**: the app shows the chip, the magic card
  features and which modes fit, with the reason when one does not; the
  README has the matrix per mode. Tested on a plain MIFARE Classic 1K only.
- **Spoolman connector**: native tag links (Spoolman 0.27.0 or newer),
  spool list with archived spools on request, link (move after confirmation
  if the tag belongs elsewhere), unlink, find by tag (spool, else
  filament); server address with base path, optional HTTP basic
  authentication with the password in the keychain and a warning before it
  is sent over `http://`. Tested 2026-12-12 against Spoolman 0.27.1 and
  0.26.1 in local containers; reverse proxy, HTTPS and HTTP basic
  authentication not tested.
- **OpenSpool on NTAG213/215/216** (firmware 10, protocol 2): OpenSpool NDEF
  records, filament data from SpoolmanDB including temperatures, weights,
  diameters and the material name (extra field `material`); filament type
  and material are checked against each other (an empty field is filled
  in, another base material asks to keep both or adjust), so are color and
  color code (a changed code becomes a named own color, saved locally and
  deletable);
  optional NTAG
  password or permanent lock. The old MIFARE Classic format
  (FTG1) was removed. Not tested on a real tag.
- **OpenSpool on MIFARE Classic 1K/4K** (NXP AN1304: MAD and NDEF sectors,
  blank tags are formatted), with the same protection choices: key B
  `FFFFFFFFFFFF`, secret key B from the password store, or permanently
  read-only. 7-byte UIDs with a warning. Tested (firmware 12, 2026-12-04)
  on a blank MIFARE Classic 1K with a 4-byte UID: formatting, writing,
  reading, password and its removal. Not tested: 4K, 7-byte UIDs, permanent
  lock, OpenSpool's ESPHome firmware.
- **Password store**: named NTAG passwords in the system keychain
  (QtKeychain), UID mapping, encrypted export/import (libsodium).
- **Bambu Lab**: read original tags (UID-derived keys), dump database with
  9536 original dumps; clone onto magic cards by card type: Gen 4 GTU
  (backdoor write), UFUID (backdoor write, then sealing), FUID, Gen 2/CUID
  (with a warning that the AMS can make them unusable); Gen 1 refused. Gen 4
  and UFUID clones are read back with the Bambu keys. Tested (firmware 12,
  2026-12-04): `bamburead` on one original tag. Tested in the Bambu tab: one
  original tag read, dump saved and kept after a restart. Firmware 13
  reselects the card before each key fallback, so a blank CUID no longer
  stops at sector 0 (found on hardware 2026-12-10). Firmware 14 (protocol 5)
  adds `mfcwprobe`: after each clone and with *Check AMS safety* the app
  tests, without writing, whether block 0 still accepts writes (issue #41).
  Tested (firmware 14, 2026-12-10) on one new Gen 2/CUID card: clone written
  and read back like the dump (key B is not readable); the AMS check found
  block 0 writable with key A and warned, block 0 stayed unchanged.
  Firmware 16 refuses a `bambukdf` UID longer than 16 bytes with
  `invalid_argument`; before, it overflowed a buffer (ESP32 in QEMU: crash
  and restart with 2000 bytes, 2026-12-11). On the NodeMCU firmware 16 is
  flashed and reports v16; the long-UID refusal is not tested there.
  Firmware 17 (protocol 6) lets `mfcwrite` write block 0 alone
  (`"block0":true`, BCC checked first); the app writes Gen 2/CUID and FUID
  clones with it, every block read back. Tested in an emulator (rp2040js
  with an emulated RC522 and Gen 2 card, 2026-12-11): same card content as
  a `bambuwrite` clone of firmware 16. Tested on the NodeMCU (firmware 17,
  2026-12-11) on one Gen 2/CUID card: clone written with the new UID, read
  back like the dump, AMS check warned (block 0 writable with key A).
  Not tested: other magic cards, the result "refuses writes". Own scans get key A derived from the
  UID (a tag never returns it); before, a clone of an own scan carried key A
  `000000000000`. Checked against all 9536 collection dumps. Reading a tag
  no longer overwrites a stored dump with the same UID (it lost key B).
  Own scans are saved in the user's data folder with their own index; the
  build copy of `data/` dropped them from the index on every relink
  (found 2026-12-11). Older scans are copied there on start. Tested with
  ctest; with a real tag **not tested**.
- **Diagnostics**: tag info with magic card detection (tested on a plain
  MIFARE Classic 1K, not on magic cards), sector scan for Mini, 1K and 4K (tested on a blank 1K;
  firmware 18 finds keys after a wrong one, before only `FFFFFFFFFFFF`;
  tested 2026-12-11 on the NodeMCU with an NDEF-formatted card), NTAG
  details, ping (tested), Bambu key derivation, raw console. Tag analysis
  (content, keys, access bits in plain text, resettable or not) and reset
  per tag family: MIFARE Classic with known keys, Gen 1a/UFUID backdoor,
  Gen 4 GTU, NTAG213/215/216. The MIFARE Classic write steps reset one
  Gen 2/CUID clone on hardware (2026-12-10); analysis and the other
  procedures not tested on hardware.
- **Flash firmware** in the sidebar (ESP8266): esptool 5.7.0
  release binary downloaded by CMake with a SHA-256 check, firmware built
  with arduino-cli and shipped next to the program, another `.bin`
  selectable, firmware version checked after reconnecting. Tested on Linux
  x86_64 (2026-12-10): firmware 14 flashed onto the NodeMCU, the reader then
  reported v14. Windows and macOS not tested. ESP32 family (2026-12-11):
  same esptool call with the settings of the arduino-esp32 upload, not
  tested. Update offer (2026-12-11, firmware 15): after connecting, a
  newer shipped firmware shows in the sidebar with a button; a reader with
  an older protocol gets a dialog. Tested on the NodeMCU (v14 → v15 and
  v15 → v16, notice gone after flashing); the dialog only in automated
  tests. Raspberry Pi Pico (2026-12-11): restart into the boot loader at
  1200 baud, UF2 copied to its drive after checking Board-ID and UF2
  family; automated tests only, not tested on hardware.
- **ESP32 family (experimental)**: one sketch for ESP8266 and ESP32, ESP32-S2, -S3, -C3,
  -C5, -C6, -H2, -P4 and -S31 (arduino-esp32 4.0.0), UART0 plus the
  USB-Serial/JTAG port where the chip has one, pins and boot pin warnings
  in the sidebar. Compiled for all chips; protocol tested in QEMU without
  RC522 (see README); not tested on hardware. The sidebar marks the
  chips *(experimental)*.
- **Raspberry Pi Pico (experimental)**: the same sketch, moved to
  `firmware/OmniSpool/`, for RP2040 (Pico, Pico W) and RP2350 (Pico 2,
  Pico 2 W) with arduino-pico 6.5.0, one UF2 per chip, over the board's USB
  port. Compiled for both; the RP2040 firmware passes the protocol tests
  in the rp2040js emulator without RC522 (see README); not tested on
  hardware. The sidebar marks them *(experimental)*.
- **Reader firmware RAM** (firmware 17, 2026-12-11): one line buffer per
  serial port (2208 characters) holds the request and then the tag data of
  the reply; own in-place JSON parser and writer instead of ArduinoJson;
  replies go straight to the port; strings stay in flash. Measured for the
  RP2040 in rp2040js with emulated tags: static RAM of the sketch 2498
  instead of 5962 bytes, heap a constant 136 bytes (the sketch allocates
  nothing) instead of up to 9796 bytes, stack at most 992 instead of 1864
  bytes.
  ESP8266 build: 32084 instead of 37960 bytes of global RAM. The emulator
  run of 113 requests gives the same replies and tag contents as firmware
  16, except the identification (`fw`, `proto`, `maxline` 2208, `opts`),
  `line_too_long` above 2208 characters and control characters, which are
  now escaped. On the NodeMCU (2026-12-11) firmware 17 was flashed from the
  app and reports v17; 45 requests without a tag (JSON edge cases, errors,
  options) gave the same replies as in the emulator, 2208 characters were
  accepted and 2209 and 9000 refused, `bamburead` of a Bambu clone matched
  its collection dump (data blocks, access bits) and `bambukdf` its 16
  keys A. RAM not measured on hardware.
  Firmware 19 (protocol 7, 2026-12-11): lines of at most 300 characters,
  no `bambukdf`, `bamburead` and `bambuwrite` (one-time exception before the
  first release, PROTOCOL.md), `ntagread` with page ranges; the app splits
  long commands and derives the Bambu keys. Measured for the RP2040 in
  rp2040js with emulated tags: static RAM of the sketch 574 bytes, stack at
  most 760 bytes, heap 136 bytes. NTAG216 written and read in parts, a
  Bambu tag read with `mfcread` and a clone written sector by sector give
  the same tag contents as firmware 16. On the NodeMCU (2026-12-11)
  firmware 19 was flashed from the app and reports v19; 41 requests without
  a tag gave the same replies as firmware 17 apart from the identification,
  300 characters were accepted and 301 and 9000 refused, the three Bambu
  commands answer `unknown_command`, invalid `ntagread` ranges and
  `mfcread` with 19 blocks are refused, and `mfcread` of 18 blocks returned
  288 bytes in one reply. With the app (2026-12-12, one Gen 2/CUID card):
  tag info, sector scan and analysis; OpenSpool on MIFARE Classic written,
  read back, protected with a password (key B), stopped without the
  password and unprotected; a blank card formatted for NDEF; reset; a
  Bambu clone written with `block0` and `mfcwrite`, read back with
  `mfcread` and the derived keys (16 of 16 sectors), AMS check warned.
  The write checks refused a clone onto a written card, OpenSpool onto the
  clone and removing a password that is not there. `tst_hardware` with
  firmware 19: the MIFARE Classic and protocol tests pass, the NTAG tests
  are skipped (no NTAG at hand). NTAG with firmware 19
  (page ranges, split writes) and reading an original Bambu tag with
  firmware 19 are not tested on hardware; RAM not measured on hardware.
- **Firmware 24** (protocol 10): on the ESP32 family `cfgset` refuses the
  pins the app does not offer (flash, PSRAM, USB, UART0) with
  `invalid_argument`; firmware 23 accepted the flash pin GPIO6 on the ESP32
  and the chip restarted through its watchdog. Tested in QEMU (ESP32, -S3,
  -C3, -C5, -C6, -H2, -P4) and on two ESP32 boards and an ESP32-C3;
  flashed and checked on the NodeMCU (ESP8266) and a Pico (RP2040); -S2 and
  -S31 **not tested**.
- **Firmware 23** (protocol 10): own reader drivers instead of the
  MFRC522 library; the firmware finds an MFRC522 on SPI or on I²C at 0x28
  (M5Stack RFID2), the app sends chip, bus and pins (`cfgget`, `cfgset`,
  not stored on the device); CLI `--reader-setting`. Tested in the RC522
  emulator (SPI and I²C) and with chip models in `tst_readers`; **not
  tested** on hardware.
- **ST25R3916, ST25R3916B** (firmware 29, protocol 15, experimental): own
  driver for SPI and I²C (0x50), IRQ line optional; `auto` finds it as
  the last chip per bus. Crypto1 for MIFARE Classic runs in the firmware
  (adapted from M5Unit-NFC, MIT); the supply mode follows the chip's own
  measurement. Magic card functions stay off for it. To be checked on a
  module: waiting without the IRQ line, collisions with two tags, 4-bit
  answers, the supply measurement at 3.3 V. Tested with a chip model in
  `tst_st25r3916`; **not tested** on hardware. MFRC522 on the NodeMCU with
  firmware 29 as before (2026-12-15: `tst_hardware` 8 passed, 3 skipped
  without NTAG; OpenSpool and Bambu clone, also without a reset in
  between; reader settings with `st25r3916`).
- **PN7150, PN7160, PN7161** (firmware 28, protocol 14, experimental):
  one NCI driver for I²C and, for the PN7160, SPI, with IRQ and VEN; used
  only when the reader setting names the chip. It sends no configuration
  writes and no raw frames, so magic card functions stay unavailable with
  these chips. PN7160: three NCI 2.0 details follow the Electronic Cats
  PN7150 library 3.1.1 (README); to be checked against the NCI 2.0
  specification or by logging on a module. Tested with an NCI model in
  `tst_pn71xx`; **not tested** on hardware. MFRC522 on the NodeMCU with
  firmware 28 as before (2026-12-14: `tst_hardware` 8 passed, 3 skipped
  without NTAG; OpenSpool and Bambu clone, also without a reset in
  between; reader settings with `pn7150` and `pn7160`).
- **PN5180** (firmware 27, protocol 13, experimental): own driver for SPI
  with BUSY and RST; used only when the app's reader setting names it, the
  app proposes a free BUSY pin per board and shows the 5 V and 3.3 V
  supply per board. Magic card functions stay off for it. Tested with a
  chip model in `tst_pn5180`, collisions included; **not tested** on
  hardware. MFRC522 on the NodeMCU with firmware 27 as before (2026-12-14:
  `tst_hardware` 8 passed, 3 skipped without NTAG; OpenSpool and Bambu
  clone, also without a reset in between; reader settings with `pn5180`).
- **CLRC663** (firmware 26, protocol 12, experimental): own driver for
  SPI and I²C (0x28–0x2B), also MFRC630 and MFRC631; the firmware probes
  it first on each bus, reading only, and never writes its EEPROM. The app
  offers it as *(experimental)* and keeps magic card functions off for it.
  Tested with a register model in `tst_clrc663`, collisions included;
  **not tested** on hardware (Elechouse CLRC663 V1 modules next). MFRC522
  on the NodeMCU with firmware 26 as before (2026-12-14: `tst_hardware` 8
  passed, 3 skipped without NTAG; OpenSpool write, read and reset; Bambu
  clone onto a Gen 2 card, read back and reset; without a reset in
  between OpenSpool overwrites OpenSpool, while a clone onto a written
  card, a clone over a clone and OpenSpool onto a clone are refused with
  the content unchanged; reader settings with `clrc663`).
- **PN532** (firmware 25, protocol 11, experimental): own driver for SPI
  and I²C (0x24); the firmware finds it after an MFRC522 on each bus, the
  app offers it as *(experimental)* and keeps magic card functions off for
  it. Tested with a chip model in `tst_pn532`; **not tested** on hardware
  (Elechouse PN532 V3 modules next: SPI and I²C on the NodeMCU, then
  magic card probes and raw frames). MFRC522 on the NodeMCU with firmware
  25 as before (2026-12-14: `tst_hardware` 8 passed, 3 skipped without
  NTAG; OpenSpool write, read and reset; reader settings with `pn532`).
- **Toolhead boards** (firmware 24, experimental): FYSETC H36 Combo
  V1.3/V2.0; BTT EBB SB2209/SB2240 CAN, EBB36/42 CAN V1.x, EBB36/42 Gen2,
  EBB PRO R1, EBB SB2209 USB; LDO Nitehawk-SB V1/V2; Mellow Fly SB2040
  V1–V3, SHT36 V3; MKS THR36/42. One image per board with the pins at the
  connector from the makers' schematics; heater gate low, other CS pins
  high; I²C only where SPI is not usable at a connector. Notes on supply,
  24 V and jumpers in the sidebar; flashing over ROM DFU or UF2; CLI level
  8. Builds and ctest only; **not tested** on hardware (Nucleo boards
  with the same chips next).
- **Maker boards** (firmware 24, experimental): Adafruit Feather M0
  Express, QT Py M0, Feather M4 Express, ItsyBitsy M4, Metro M4, Feather
  nRF52840 Express; Seeed XIAO SAMD21 and nRF52840; Arduino MKR WiFi 1010,
  Nano 33 IoT and Due; WeAct Black Pill F401CC and F411CE. One image per
  board; the app recognizes the board by chip and USB ID, makes UF2 files
  from `.bin` and `.hex`, flashes with bossac (1200-baud reset, boot loader
  port) or dfu-util (BOOT0). Builds and ctest only; **not tested** on
  hardware.
- **Arduino boards** (firmware 22, experimental): Uno, Nano, Mega 2560,
  Leonardo, Nano Every, Uno R4 Minima and WiFi; flashing with avrdude,
  dfu-util and bossac shipped next to the app. The AVR images pass
  avrdude's dryrun programmer; **not tested** on hardware.
- **Firmware 22** (protocol 9, 2026-12-12): protocol names and tables in
  flash (`PROGMEM`), 1032 bytes more free RAM on the ESP8266; replies
  unchanged. Tested on the NodeMCU and in the RC522 emulator.
- **Reader protocol 9** (firmware 21, 2026-12-12): `mfcwrite` refuses a
  block 0 whose SAK is not MIFARE Classic or whose ATQA claims a longer
  UID (many Gen 2/CUID cards answer with these bytes and would no longer
  be MIFARE Classic to any reader); `mfcread`/`mfcwrite` option `anytype`
  reaches such a card, and the reset writes SAK and ATQA back. Found by
  destructive tests on Gen 2/CUID cards (2026-12-12, announced and agreed
  each): firmware guards against a wrong BCC and inconsistent access bits
  hold; a sector with unknown keys and OpenSpool's permanent lock are
  refused cleanly by every write; a wrong SAK hid a card from OmniSpool
  (repaired with a test build); a tag taken away while a sector trailer is
  written can lose that sector for good (test build cutting the field:
  2250–3500 µs into the write), data blocks stay repairable; host crashes
  and aborts at any write leave states that `tag reset` repairs. The app
  now writes each trailer as few times as possible, says "keep the tag on
  the reader", tells a removed tag from a refused key, warns that a locked
  magic tag keeps a writable block 0, retries the greeting after a cut-off
  line and shows translated reader errors. Tested on hardware (NodeMCU,
  firmware 21, one Gen 2/CUID card, 2026-12-12): flashing through the
  CLI, the block 0 and `anytype` checks, the rescue of a card set to SAK
  00/ATQA 0044, OpenSpool write and reset, three CLI kills during a write
  (one left a cut-off line; the greeting retry still found the reader).
  **Not tested** on hardware: the message for a tag removed during a
  reset, the lock note and the app (GUI).
- **Reader protocol 8** (firmware 20, 2026-12-12): `scan` takes optional
  `keys`, one per sector from sector 0, and tries each as key A and B before
  its built-in list; the app's sector scan (Diagnostics and `omnispool-cli
  tag scan`) sends the keys A derived from the UID. After a refused write
  test the scan now selects the card again, so the next sector's first key
  is not lost. Emulator (rp2040js): a Bambu tag with keys 15 of 15 sectors
  (without keys none), a blank tag with wrong keys still all sectors with
  `FFFFFFFFFFFF`, a tag with a password as key B found with it; invalid
  `keys` refused before tag access; all other replies and tag contents as
  with firmware 19. RAM: sketch 582 bytes static (firmware 19: 574), stack
  744–768 bytes (one run showed 816 bytes for `ntagread`, the next 752).
  On the NodeMCU (2026-12-12): Bambu clone 15 of 15 sectors in 0.7 s with
  keys, 77.2 s and none without; blank card 1.62 s with the wrong keys,
  0.70 s without; `tst_hardware` passes (NTAG tests skipped, no NTAG); the
  app's flows (read, write, password, reset, Bambu clone and read, scan,
  refusals) pass again.
- **Command-line interface** (level 1, 2026-12-12): `omnispool-cli` with the
  commands that keep the content of a tag, `version`, `capabilities`, `ports`, `info`, `tag info`,
  `tag analyse`, `tag scan`, `ntag details`, `openspool read`, `bambu read`
  and `bambu keys`, text or JSON output, fixed exit codes and a compatibility
  rule like the protocol's ([docs/CLI.md](docs/CLI.md)). The reading flows,
  `WriteGate` and the questions before risky steps moved into the core
  library (`omnispool_core`, no Qt Widgets), which app and CLI share; the
  app asks through `DialogAsker` with unchanged dialogs. Level 2
  (2026-12-12) adds `openspool write`, `openspool unprotect`, `tag reset`
  and `bambu clone`: the write flows (`OpenSpoolWrite`, `TagResetFlow`,
  `BambuClone`) moved into the core as well, every write goes through
  `WriteGate`, questions are answered by `--confirm <id>` (the permanent
  ones only that way) and passwords come from the keychain or stdin.
  Level 1 tested on the NodeMCU (2026-12-12, one Gen 2/CUID card): every
  command with MIFARE Classic, and the app's flows again after the move
  (read, write, password, reset, Bambu clone and read, refusals); NTAG only
  simulated. Level 2 on the same card (2026-12-12): OpenSpool write,
  password, unprotect, reset, Bambu clone and the refusals with the CLI,
  and the app's flows again; locking and sealing only simulated. Level 3
  (2026-12-12) adds `spoolman check/spools/link/unlink/find`, `firmware
  check/flash`, `passwords list/add/remove/export/import` and `raw`; the
  Spoolman steps (`SpoolmanLink`) and flashing with reconnect and version
  check (`FirmwareUpdate`) moved into the core. Spoolman tested against
  0.27.1 and 0.26.1 in local containers, with the CLI and the app;
  `firmware check`, `firmware flash` (firmware 20, version confirmed) and
  `raw` on the NodeMCU; `passwords` with the system keychain.
- **Documentation**: README with automatically rendered screenshots,
  CONTRIBUTING.md and AGENTS.md.

## 1. Command-line interface: what is left

- **GUI tests** (planned): state of every control per connection and
  firmware, every dialog answered with yes and no, keyboard use, both
  languages with screenshots.
- Later, on demand: a JSON mode over stdin/stdout with a lasting
  connection for front ends in other languages.

## 2. Every suitable tag in every mode: what is left

Goal: a mode accepts every tag that technically meets its requirements.
Every other tag gets a clear error that names the tag and what the mode
needs, instead of a generic failure.

- **Hardware tests** of everything marked "not tested" above: NTAG215/216,
  MIFARE Classic 4K and permanent lock, magic cards (Gen 2/CUID, FUID,
  UFUID, Gen 4 GTU), OpenSpool's ESPHome reader.
- **OpenSpool on other NFC Forum Type 2 tags** with enough memory (MIFARE
  Ultralight EV1 and others; capacity check as for NTAG).
- **OpenSpool on MIFARE Classic tags formatted by other tools** with a
  different NDEF sector layout (today refused with a message).
- **Bambu Lab clone onto Gen 3 (APDU commands) and GDM cards** (magic
  authentication); today refused with a message.

## 3. English code comments

All comments in `src/`, `tests/`, `firmware/`, `tools/` and the CMake files
are translated to English (new code is already written with English
comments, see CONTRIBUTING.md). No functional changes in the same change.

## 4. Configurable firmware and flashing

- One prebuilt firmware per microcontroller with all reader drivers; the
  app sets reader type and pins (firmware 23: MFRC522 on SPI or I²C, not
  stored on the device).
- Firmware and app built by a GitHub Action (today `firmware/images` is
  renewed by hand, see Done).

## 5. More diagnostics

- **Sector scan with keys from the app** (finding 2026-12-12): the firmware
  scan tries only its built-in list of 46 keys, each as key A and B with a
  reselect after every failure. On a Bambu clone (keys derived from the UID)
  it found no key and took 78.9 s and 78.7 s (firmware 19, NodeMCU,
  measured), while the app's tag analysis opened all 16 sectors with the
  derived keys. Done in firmware 20 (see "Reader protocol 8" above).

Key test, saving and comparing dumps, antenna and range test, reader chip
version and self-test. Reset of GDM and Gen 3 cards. Reading original
FM11RF08S tags through their backdoor key (authentication command 64h,
Proxmark3 `mf_backdoor_dump.py`) needs a test whether the RC522 can send it.

## 6. More reader platforms

One sketch for all boards with a shared protocol library
([firmware/README.md](firmware/README.md)). Candidates, requirements and
build tests:
[docs/research/readers-and-controllers.md](docs/research/readers-and-controllers.md).

- Microcontrollers: boards that meet the requirements: Seeed XIAO MG24,
  LGT8F328P
  ([requirements check](docs/research/readers-and-controllers.md#requirements-check-2026-12-12)).
- Maker and toolhead boards (done, see above): test on hardware.
- NFC-V on the ST25R3916
  ([popular readers](docs/research/readers-and-controllers.md#popular-readers-survey-2026-12-12)).
- Readers the app talks to directly, without OmniSpool firmware: ACR122U
  (PC/SC), Proxmark3 Easy and Chameleon Ultra (their own firmware and
  protocols). They are app-side backends, not firmware targets; the RC522's
  limits (e.g. for magic card commands) do not apply to them. Further PC/SC
  candidates with ISO 15693: ACR1552U and ACR1581U.
- A ping-based smoke test that works on every platform.

## 7. OpenPrintTag

Read and write [OpenPrintTag](https://openprinttag.org) tags (ISO/IEC 15693,
NFC-V) with a reader chip that supports them (commands `i15inv` and
`i15xfer`, see "NFC-V tags" above).

## 8. Builds and releases for all platforms

Continuous integration that builds and tests the app on Windows, Linux and
macOS, each on x86_64 and ARM64 where runners exist, and publishes release
packages. Until then, untested platforms are marked "not tested" in the
README.

A test suite in two levels, in place before the first release: required
tests run during development; before every release the release scripts
run the full suite, including the optional tests (real readers, every tag
type, write endurance of test cards, Spoolman in a local container). The tests also look for gaps in the
reader protocol and the program's interfaces.

Before the first release: rework the README into a much shorter text.

## 9. More connectors

Filament database and Bambu dump updates from within the app, write-back to
Spoolman, a connector framework for further targets (e.g. Home Assistant).

## 10. Touch display and hardware buttons

A touch profile of the app for small displays next to the printer, and
optional hardware buttons on the reader ("Write", "Read", "Next preset")
reported over the serial protocol (event `button`, reserved in protocol 3).
