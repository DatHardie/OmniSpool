# Changelog

## 0.0.1 (not released yet)

Reader firmware 39, protocol 20, command line level 18. The program needs reader firmware 32 or
newer and offers the update after connecting.

**2026-12-22**
- LCDWIKI ES3C40P: readers over SPI on the connector with IO2 to IO21, tested with a CLRC663
- CLRC663: MIFARE Classic works on hardware; before, noise broke every login
- CLRC663: NTAGs can be written; before, the tag disturbed the answer while it saved a page
- PN532: OmniSpool notices when an NTAG refuses a write, for example without the password; before,
  protecting a tag stopped with an error
- PN532: genuine NXP NTAGs were reported as clones, their signature did not fit the buffer (not tested
  with a genuine one)
- A board that cannot read its firmware from the flash memory gets one clear message in the log
- LCDWIKI ES3C40P firmware v1018: a sound while a process started on the screen reads or writes the tag,
  so that you know how long to hold still: electric arc, humming, ticking, crackling or off. After a
  question the board waits 10 seconds for the tag, also when it writes OpenSpool
- LCDWIKI ES3C40P firmware v1017: tones for a placed tag, success, errors and questions, each one of
  your choice or off
- LCDWIKI ES3C40P firmware v1016: signed updates over Wi-Fi from the GitHub releases, prepared; the page
  stays hidden until there is a key
  ([building.md](docs/building.md#updates-over-wi-fi))
- Tag passwords go to the LCDWIKI ES3C40P over USB, too: **Passwords → Send to the display device**
  (`passwords send`), confirmed on its screen
- Reader firmware 39: a break while a password is written to an NTAG no longer locks the tag with a
  password nobody knows
- LCDWIKI ES3C40P firmware v1015: the display also protects OpenPrintTag tags (ICODE SLIX2) with a
  password (not tested)
- LCDWIKI ES3C40P firmware v1014: the display protects OpenSpool tags with a saved or new random
  password and writes and resets tags whose password it has saved
- LCDWIKI ES3C40P firmware v1013: tag passwords can be saved on the display device, encrypted with the
  key on the microSD card, and imported and exported as files; writing tags with them comes later
- Password export: **For the display device** (`passwords export --for-device`) writes a file the
  LCDWIKI ES3C40P can import
- Tag passwords: after an interrupted password change or reset, every password the tag may have is
  tried, the factory one too; nothing is written if the new password cannot be noted
- LCDWIKI ES3C40P firmware v1012: more room for the firmware
- Updating the LCDWIKI ES3C40P over USB keeps what is saved on it (language, Wi-Fi, Spoolman server)
- LCDWIKI ES3C40P firmware v1011: the display clones Bambu Lab tags onto magic tags, from the dump
  collection or your own scans on the microSD card (tested with Gen 2/CUID), and resets clones
  without their dump
- LCDWIKI ES3C40P firmware v1010: the display also connects to Spoolman over HTTPS, with a public
  certificate (not tested) or one of your own
- LCDWIKI ES3C40P firmware v1009: the display lists the spools of a Spoolman server, links and unlinks
  tags and writes the data of a spool (http only; linking not tested with a real server)
- LCDWIKI ES3C40P: modes you do not use can be turned off in the settings
- LCDWIKI ES3C40P firmware v1008: Wi-Fi, set up on the display; the password is saved encrypted, its
  key on the microSD card
- LCDWIKI ES3C40P firmware v1007: the display reads original Bambu Lab tags and saves the dumps on a
  microSD card (not tested with an original tag)
- Bambu Lab: dumps copied into the user data folder are found without an index
- Bambu Lab: dumps with invalid access bits, 13 of the shipped ones, are refused before the first
  write
- Bambu Lab: key B comes from the UID, too; clones of own scans are complete, and clones can be reset
  without their dump
- LCDWIKI ES3C40P firmware v1006: the display reads and writes OpenPrintTag tags (not tested with a
  real tag)
- OpenPrintTag: writing a new spool also repairs a damaged area for the printer
- LCDWIKI ES3C40P firmware v1005: the display writes OpenSpool tags, with the SpoolmanDB filament
  list or your own values
- LCDWIKI ES3C40P firmware v1004: the display shows the tag on the reader and resets tags without
  a PC; settings for the display timeout and the language
- The app and `omnispool-cli` report a reader that is in use on its own display (`busy`)

**2026-12-20**
- LCDWIKI ES3C40P firmware v1003: screen font with umlauts (Noto Sans); the test screen switches
  between English and German and keeps the choice; the display turns off after 30 seconds

**2026-12-19**
- LCDWIKI ES3C40P firmware v1002: display and touch with a test screen; the display turns off
  after 3 minutes without a touch, a touch wakes it
- LCDWIKI ES3C40P (ESP32-S3 with display): own firmware image (v1001), reader over I²C on the
  IIC header
- Reader firmware 38, protocol 19: firmware can name the board it was built for (`board`); the
  app and `omnispool-cli` then flash only that board's firmware onto it
- ICODE SLIX2: OmniSpool reads the NXP signature and warns about tags that are no NXP original,
  in the analysis, before writing and on the command line
- Reader firmware 37: an SPI reader setting with SS, RST, BUSY or IRQ on a pin of the SPI bus is
  refused, and SPI works again after an I²C setting that used its pins; before, SPI could stay off
  until the board restarted
- Reader firmware 37: the RC522's reset pin no longer floats after the reader was looked for again

**2026-12-18**
- OpenPrintTag: read and write material data on NFC-V tags in a new tab and with
  `omnispool-cli openprinttag`; password protection or permanent lock on ICODE SLIX2
- Filament list: density, bed temperature and empty spool weight from SpoolmanDB
- Diagnostics: the analysis shows the password protection of ICODE SLIX2 tags
- Flashing a board with a boot loader drive: the question says that the file manager may open
  a window for the drive
- NTAG: OmniSpool reads the NXP signature and warns about tags that are no NXP original, in the tag
  info, the analysis, before writing and on the command line
- Reader firmware 36: a new NTAG password and its removal apply at once, also on clones that apply
  them only after power-up; setting a password checks that the tag refuses writing without it
- A write split into parts no longer writes the first parts when the whole does not fit on the tag
- Flashing can be cancelled; a boot loader drive that fails at the last block and a board that does
  not come back count as failed
- Filament list: entries listed in several blocks of SpoolmanDB keep all weights and diameters;
  temperatures that disagree stay empty. A download is saved in the user data folder
- Spoolman: unlinking goes on when a tag was already removed on the server
- Diagnostics: a command without an answer says so in the output
- Sidebar: MKS THR with an RC522 on I²C no longer sends GPIO 0 as reset pin

**2026-12-17**
- The saved Spoolman password is sent only to the server it was entered for
- The firmware update question names the board and warns when several boards look the same
- No other reader action can start while OmniSpool waits for the keychain during a write
- A reader that restarts during an action no longer blocks the program for two minutes
- OpenSpool tab: texts no longer overlap, the window fits lower screens
- Sidebar: the note about fixed pins appears only for 8-bit AVR boards

**2026-12-16**
- Clone tag: copy a MIFARE Classic, NTAG or NFC-V tag onto another one of the same kind
- NFC-V tags (ISO 15693): read the memory and write single blocks, with the PN5180, CLRC663,
  PN7150 and PN7160
- The firmware of 33 boards is part of the repository; CMake downloads missing libraries, so a
  clone builds without further setup. Tested on Windows 11
- The app names missing firmware files instead of only opening a file dialog

**2026-12-15**
- Safer writing: a permanent lock starts only after all data is written and checked; stopped
  writes and resets can be continued; a tag swapped during an action is not written
- Passwords show all 12 characters that MIFARE Classic tags need
- Flashing no longer touches other devices on the selected port or drives of other boards
- Command line: final structure for the first release
- Reader module ST25R3916

**2026-12-14**
- Reader modules PN532, CLRC663, PN5180, PN7150 and PN7160
- Maker boards (SAMD21, SAMD51, nRF52840, Due, Black Pill) and toolhead boards (BTT, FYSETC, LDO,
  Mellow, MKS)

**2026-12-13**
- RC522 also over I²C, M5Stack RFID2; the app sends reader, bus and pins to the board
- Arduino Uno, Nano, Mega 2560, Leonardo, Nano Every, Uno R4

**2026-12-12**
- Command line `omnispool-cli`
- Sector scan finds the keys of Bambu Lab clones; magic cards with a wrong type in block 0 can be
  reset

**2026-12-11**
- ESP32 family and Raspberry Pi Pico
- Firmware update offered in the sidebar, search for boards, current step in the status bar

**2026-12-10**
- Every tag is checked before it is written; tag analysis and reset
- Flash the reader firmware from the app
- Bambu Lab: check whether the AMS could overwrite a clone

**2026-12-04**
- First version: Spoolman, OpenSpool, Bambu Lab, diagnostics, password storage, German translation
