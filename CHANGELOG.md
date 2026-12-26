# Changelog

## 0.0.1 (not released yet)

Reader firmware 53, protocol 22, command line level 25. The program needs reader firmware 32 or
newer and offers the update after connecting.

**2026-12-26**
- **Clone tag**: a Gen 2 tag whose access bits lock block 0 is refused before anything is written, with the
  hint to reset it; until now the other sectors were written first
- App: the dialog for sending passwords to the display says that they go over USB in clear text
- Display: the firmware image leaves out the texts of functions that only the app and the command line offer
- Before a permanent lock and before writing a FUID or UFUID tag, the app asks with a check box that has to be
  ticked, as the display does
- **Clone tag**: a Bambu Lab tag is copied only onto a tag that takes its UID; with another UID nothing could open
  the copy again. Before an unformatted NTAG gets its format, which cannot be undone, it asks with `ntag-cc`
- NTAG: a tag that leaves while it is locked ends with `lock_incomplete`; it may be locked
- **Clone tag**: block 0 of a Gen 3 or GDM tag is no longer written, as for a Bambu Lab clone; the content is
  still copied
- `omnispool-cli ports` leaves out serial ports without hardware behind them, as the app does

**2026-12-25**
- OpenSpool on MIFARE Classic: a permanent lock that stopped half way can be finished, write the same data with the
  lock again (tried with simulated tags only). On the LCDWIKI ES3C40P from firmware 1041 on
- NTAG: a permanent lock that stops after its first step ends with `lock_incomplete`; the tag is read-only by then
- LCDWIKI ES3C40P: a Spoolman or password import question nobody answers ends after two minutes, so the screen goes
  dark again; a quick second tap no longer answers the question that follows. Needs firmware 1041
- LCDWIKI ES3C40P: lists scroll smoothly, 60 pictures per second instead of 10; the screen runs within the limits of its
  data sheet. Needs firmware 1039
- **Reset tag**: after the question OmniSpool checks that the clone still lies there; an original Bambu Lab tag with the
  same UID that was swapped in is not erased. On the LCDWIKI ES3C40P from firmware 1039 on
- Bambu Lab clones on FUID tags: a clone that stopped halfway can be finished, write the same filament and color again
  (tried with simulated tags only). On the LCDWIKI ES3C40P from firmware 1039 on
- Connecting over USB: OmniSpool asks the reader at once instead of after 1.5 s, so every call of `omnispool-cli` with
  a reader is that much shorter. It still waits for a board that restarts when its port opens
- ESP32-S3, C3, C5, C6, H2, P4 and S31: a command that arrived while the board started blocked its USB port until it was
  unplugged. Tried with the ESP32-S3. Needs firmware 51, on the LCDWIKI ES3C40P 1039
- MIFARE Classic: writing and resetting ended now and then with "Writing failed" although the tag had stored the keys; the
  reader now looks a second time. Seen with a Gen 2 tag on the CLRC663. Needs firmware 52, on the LCDWIKI ES3C40P 1040
- Sector scan: four keys of the built-in list were miscopied and fitted no tag; they are now the published ones (mfoc,
  Proxmark3)
- `tests/release_tests.py --endurance N`: every format a tag holds N times in random order (write, read back, reset)
- `ctest` runs the tests of the display screens in every build; the build downloads LVGL and Noto Sans for them
- OpenSpool: writing asks before it overwrites other data on the tag (another NDEF message, a TigerTag); question
  `openspool-overwrite`, command line level 25
- App: **Check AMS safety** looks at the tag on the reader itself; nothing has to be read or chosen before
- App: closing the window while a tag is written or firmware is flashed asks first
- App: a new tag password is remembered in the system keychain unless you switch that off
- The tag analysis reports `busy` instead of `no_answer` when the reader does not take a command, like all writes
- Sector scan: the Bambu Lab keys are only tried on 1K tags
- App: a long brand, material or color name that the program fills in shows its start, not its end
- OpenSpool: a MIFARE Classic tag that is formatted but holds no message reads as "no OpenSpool data" instead of
  "damaged"; a diameter like "inf" is refused
- OpenPrintTag: numbers given as text are checked like numbers; a UUID with text behind it is refused
- Bambu Lab clone: if the check after writing gets no answer, the message says so instead of "not written correctly"
- `omnispool-cli`: with a device file or link as `--port` the board is found by its USB ID again; before, a toolhead
  board with an RP2040 was offered the Pico firmware
- Flashing an own file to an ESP32 with esptool: a file with the program alone is refused, it would overwrite the boot
  loader
- LCDWIKI ES3C40P: a finger that slides off a button, a second quick tap on a Wi-Fi network and a tap that stops a
  rolling list no longer trigger anything. Needs firmware 1041
- Reader firmware: an unknown command no longer switches off the field for NFC-V tags; a tag whose 4-byte UID starts
  with 88 is read right; a garbled read after a lost write answer is repeated. Needs firmware 53
- PN5180, PN7150, PN7160, ST25R3916: a reader chip that stops answering is reported as such, further small fixes (tried
  with simulated chips only). Needs firmware 53
- `openprinttag write`: the output of a failed read given as `--data` is refused instead of counting as empty data; an
  empty object `{}` is taken as "no fields"
- OpenPrintTag tab: **Add field** for a field already in the table keeps its value
- **Tag info**: no empty brackets behind a mode without a note
- A flash that cannot start ends with `flash_failed` instead of `busy`
- Flashing a Pico: the drive of another board that was mounted meanwhile is no longer written
- Flashing a Pico on Linux: OmniSpool mounts the boot loader drive itself with udisks2 when the desktop does not, e.g.
  while the screen is locked
- Cancelling a flash on Linux really ends esptool; a part of it went on, kept the port busy and left temporary files. On
  Windows and macOS not tested
- LCDWIKI ES3C40P: while a process waits for a lifted tag, the PC gets `busy` within about a second instead of no answer
  for up to 10 seconds. Needs firmware 1039
- OpenSpool: a MIFARE Classic tag that is only partly formatted is refused before writing, with the way to
  **Reset tag**, instead of ending with "Reading failed"
- PN5180: a field that does not switch on is reported as a missing reader instead of "No tag" (tried with a simulated
  chip only). Needs firmware 51
- Arduino Leonardo and Uno R4 Minima: the program now sets DTR, without which they send
  nothing; meant for Windows, not tested
- MIFARE Classic tags are faster, most of all with a PN532 over I²C: writing an OpenSpool tag took 19 s, now 11 s,
  resetting it 22 s, now 14 s. Needs firmware 50, on the LCDWIKI ES3C40P 1038
- CLRC663: its field can garble the data lines to the board; a setting that arrived wrong stayed until the reader
  was searched again, and tags seemed lost. The firmware now checks the settings before every command and repairs
  them; the LCDWIKI ES3C40P also uses another clock. Needs firmware 49, on the LCDWIKI ES3C40P 1037
- One lost answer no longer ends a command: the reader selects the tag again and repeats the login or the read.
  Needs firmware 49, on the LCDWIKI ES3C40P 1037; not on 8-bit Arduinos
- Magic tags and Bambu Lab clones with a PN532, tried with a Gen 2/CUID tag. Needs firmware 49
- CLRC663, also on the LCDWIKI ES3C40P: resetting and writing MIFARE Classic tags broke off now and then with
  "Writing failed", or a known key counted as unknown. Needs firmware 45, on the LCDWIKI ES3C40P 1033
- Bambu Lab clones can be written with a CLRC663, on the command line, in the app and on the LCDWIKI ES3C40P; it finds
  magic tags. Tried with a Gen 2/CUID tag. Needs firmware 45, on the LCDWIKI ES3C40P 1033
- MIFARE Classic: when the answer to a write gets lost, the reader looks whether the tag has stored the data instead of
  giving up. Needs firmware 45; not on 8-bit Arduinos
- NTAG and sector scan: a page or block is written once more when the answer of the tag gets lost. Needs firmware 46,
  on the LCDWIKI ES3C40P 1034; not on 8-bit Arduinos
- Bambu Lab clones on UFUID and Gen 4 tags: a lost answer no longer ends the clone; a UFUID tag that sealed itself
  without a clear answer counts as sealed
- A reader chip that is unplugged or fails while in use is reported as missing instead of "No tag"; one that lost its
  power for a moment works again. Needs firmware 46, on the LCDWIKI ES3C40P 1034; not on 8-bit Arduinos
- LCDWIKI ES3C40P: "Try again" after a stopped clone from the collection no longer gives a second tag the same UID.
  Needs firmware 1034
- Bambu Lab clones go onto Gen 2/CUID tags in use, too, also over an older clone, and onto FUID tags whose UID is not
  written yet (FUID tried with simulated tags only): after the question OmniSpool empties the tag itself. Some
  Gen 2/CUID tags with an older clone need **Reset tag** first; the message says so. On the
  LCDWIKI ES3C40P from firmware 1035 on
- LCDWIKI ES3C40P: running step names, values nobody can change and texts that repeat "Done" are gone. Needs
  firmware 1035
- A failed Wi-Fi connection tells what to do instead of a number. Needs firmware 47, on the LCDWIKI ES3C40P 1035
- ESP32 boards on their native USB port, also the LCDWIKI ES3C40P: a command line that is too long gets its error
  instead of no answer. Needs firmware 47, on the LCDWIKI ES3C40P 1035
- LCDWIKI ES3C40P: one tile for Bambu Lab, as for every other format. An original tag is saved from the page of the
  tag: tap it on the start screen. Needs firmware 1035
- Flashing: when a board has no room to take the new firmware itself, the message says how to flash it
- PN7150 and PN7160 over I²C on the ESP32-H2: the app
  proposes an IRQ pin that is not used for SPI
- Reset tag: when a tag refuses the write although the key fits, the message says so instead of naming a missing key

**2026-12-24**
- **TigerTag**: new tab in the app, `tigertag read` and `tigertag write` for TigerTag (own values) and TigerTag+ (a product of the
  database) on NTAG213, NTAG215 and NTAG216; the signature of certified tags is checked, also on tags of
  other chips. OmniSpool brings the products of the TigerTag database; the tab or `database update tigertag` loads newer ones
- LCDWIKI ES3C40P: writes TigerTag and TigerTag+, names the tag on the reader, and loads the products over Wi-Fi onto the
  microSD card. Needs firmware 1028
- Writing OpenSpool over a certified TigerTag+ asks first, too: its signature is lost for good (command line: question
  `tigertag-signed`). On the LCDWIKI ES3C40P from firmware 1029 on; there, power lost during the load of the TigerTag
  products no longer costs a file
- German texts say "das Tag" everywhere. The display needs firmware 1030
- App and LCDWIKI ES3C40P: texts that only repeated what the window shows, or told protocol details, are gone;
  questions and refusals are shorter. The display needs firmware 1027
- **Reset tag** works for NFC-V tags, too, in the app, on the LCDWIKI ES3C40P and with `tag reset`: it erases the
  data and removes a saved password of an ICODE SLIX2
- OpenPrintTag: the material type follows names such as PLA+, PLA-CF or PET-G; before, it stayed "not set"
- LCDWIKI ES3C40P: the page of the tag shows its write protection
- `tag reset` and `openprinttag unprotect` report in `warnings` when an old password stayed on an ICODE SLIX2
- **Read tag** in the OpenSpool tab tells when an NTAG is protected or locked
- The app tells which firmware runs after flashing your own file
- `spoolman link` to a spool that does not exist ends with `not_found`, before with `http`
- `firmware flash`: Ctrl+C cancels cleanly (code `cancelled`); a reader that takes the firmware itself keeps the one
  before and works at once, also with `--release` and `--url`
- **Reset tag** is no longer offered when the kind of tag does not fit, e.g. an NTAG for OpenPrintTag or a MIFARE Classic
  for TigerTag. The question before resetting a Bambu Lab tag names the tags that cannot become one again
- Magic Gen 1a and UFUID tags: reset, clone and sealing stop before the first write when a covered second tag answers;
  before, that tag was changed (tried with simulated tags only)
- An NTAG is no longer called a clone when the answer with its signature collides. Readers need firmware 44
- LCDWIKI ES3C40P: a tag reset without the microSD card no longer counts for its old password once the card is back,
  unless the board was restarted in between.
  All of this needs firmware 1030 there
- OpenPrintTag: impossible values (a density below 0, a weight of 0, a lowest temperature above the highest) are
  refused everywhere; before, they were written with a warning
- OpenPrintTag: the result says when writing removed the password of the tag
- NFC-V tags: a disturbed answer is no longer taken for a locked block, which made a good tag look empty
- MIFARE Classic: when removing the password stopped just before the end, `openspool unprotect` said "no password" and
  **Reset tag** refused. Now the rest is removed, with the password; without it, `password_needed` tells so
- MIFARE Classic: removing the password tells when the directory of the tag keeps its key
- **Reset tag** is no longer advised where it cannot help or is not needed: data too large for the tag, tag lifted
  too early, reader busy, a password that is unknown or not saved
- An NTAG is recognized even if its first answer gets lost
- LCDWIKI ES3C40P: a microSD card that fails once is no longer taken for a damaged key file, which offered to delete
  all passwords. All since "stopped just before the end" needs firmware 1032 there
- **Clone tag** onto a certified TigerTag+ asks first, as writing does: its signature is lost for good (command line:
  question `tigertag-signed`)
- `openprinttag write` refuses a lowest temperature above the highest one on the tag, too
- OpenPrintTag tab: another brand no longer keeps the material type of the material before

**2026-12-23**
- NFC-V tags with a CLRC663: reading broke off in up to half of the attempts, and an ICODE SLIX2 alone on the
  reader ended with "Several tags on the reader". Tried with a real tag for the first time. Needs firmware 43
- OpenPrintTag: a disturbed answer no longer stops writing, protecting or locking a tag; a wrong password of an
  ICODE SLIX2 is named as such, and the other saved ones are tried. The permanent lock (not tested with a real
  tag) leaves out AFI, DSFID or EAS when their value could not be set before
- ESP32 boards and ESP8266: updates need no boot button any more. If the boot loader cannot be reached, the
  running firmware takes the new one over USB; an ESP32 returns to the old one if the new one does not start.
  Needs firmware 42, which has to be flashed the usual way once
- **Readers over Wi-Fi**: ESP32 boards (except ESP32-H2), ESP8266 and the LCDWIKI ES3C40P work without a cable
  once they are in your network. OmniSpool finds them (connection **Wi-Fi**, `--port wifi`, `wifi search`);
  everything goes as over USB, also flashing your own firmware file. An access password is optional
  ([how to](docs/getting-started.md#5-use-the-reader-over-wi-fi))
- They also load firmware themselves from the latest GitHub release (**Wi-Fi...**, `firmware flash --release`),
  scripts from any address (`--url`, [building.md](docs/building.md#updates-over-wi-fi))
- A full flash of an ESP32 board keeps what is saved on it
- Several NTAG or MIFARE Classic tags on the reader: every action ends with "Several tags on the reader.
  Leave only one." (code `several_tags`) before a command goes to a tag; before, some readers took one of them
  unasked, others reported no tag. Readers need firmware 41
- App and `omnispool-cli` ask before a write removes the password of a tag (`protection-remove`) or gives an
  NTAG its one-time programmable NDEF format (`ntag-cc`), and before **New spool** or `--clear` replaces
  OpenPrintTag data (`openprinttag-replace`) or a clone the data of a Gen 4 tag (`magic-overwrite`), like the
  display; scripts need `--confirm`
- NFC-V: the analysis also reads NDEF messages that fill the whole memory
- Clone tag: an NTAG whose capability container announces less memory or another NDEF version is
  refused before the first write
- Diagnostics: NTAG details read only the tag that was identified and say when it is no NTAG; Bambu keys
  are derived without a reader, from UIDs of 4, 7, 8 or 10 bytes
- "No tag on the reader" and "The tag was lost" appear in your language everywhere
- OpenSpool: the nozzle temperatures of the type or material before no longer stay when the new one has none in
  the list; enter them then
- OpenSpool: the saved password of a tag is also selected when reading it failed
- LCDWIKI ES3C40P: the saved Spoolman password stays when only the path of the server address changes
- Bambu Lab: another dump for each clone of the same color, dumps that cannot be cloned are skipped; a stored
  dump that cannot be read or belongs to another tag is kept, not overwritten or used
- Filament list: after loading it from the web, the materials of a brand keep the order of the shipped list, the
  most common ones first
- Filament forms: a brand typed in another case and a color name with a blank at the end are found in the list
- Raw console and `reader send`: tag passwords are shown as `***` (except inside `raw` frames); the console
  asks before the first command of a connection
- Reader wiring: the notes below the pins are no longer cut off; the panel scrolls when the window is too low
- Firmware update: the program says when the reader reports a board it does not know; the command line offers no
  update to a reader that reports no firmware version
- After a failed clone or block write in the diagnostics and a failed `bambu read`, a hint names the next step
- Bambu Lab clone, `bambu clone`: a dump whose keys do not belong to its UID, or with an SAK the reader
  refuses, ends with `invalid_argument` before anything is written; before, the tag was written first
- Tag passwords: an NTAG that needs its password for reading can be written with a chosen or typed password,
  unless another saved one is linked to it (not tested with a real tag); a saved password the tag refused is
  not tried twice
- `passwords add` and `--protect password` refuse `FFFFFFFF`, the password tags are delivered with, like the app
- Tag passwords: an imported password that is saved under another name while its own name is taken is not
  added again; the same on the display
- OpenPrintTag: with several weights in the filament list, the empty spool weight follows the net weight you
  enter, as on the display
- OpenPrintTag: with a reader that cannot read NFC-V the tab says so at once
- OpenPrintTag: a permanent lock that stopped half way can be finished with **New spool** and `--clear`, too
  (not tested with a real tag)

**2026-12-22**
- LCDWIKI ES3C40P, an ESP32-S3 board with a touch display that works without a PC (firmware v1021,
  [its page](docs/hardware/lcdwiki-es3c40p.md)):
  - shows the tag on the reader, resets tags and writes OpenSpool and OpenPrintTag tags (OpenPrintTag not
    tested with a real tag)
  - reads original Bambu Lab tags (not tested with one) and clones dumps from a microSD card onto magic
    tags (tested with Gen 2/CUID)
  - lists the spools of a Spoolman server over Wi-Fi, links and unlinks tags (moving and unlinking not
    tested with a real server) and writes the data of a spool; http and https
  - protects tags with saved or new passwords; they come from the PC over USB (**Passwords → Send to the
    display device**, `passwords send`) or as a file (**For the display device**, `passwords export
    --for-device`)
  - sounds while it works on a tag and at the end, each one of your choice or off (not tested: whether
    a speaker can be heard)
  - firmware updates from the PC keep what is saved on the board; over Wi-Fi it loads firmware like the
    other ESP boards
- Sidebar: Raspberry Pi Pico, ESP32 and LCDWIKI ES3C40P are no longer marked experimental, they are tested
  with a reader
- CLRC663: MIFARE Classic works on hardware; before, noise broke every login
- CLRC663: NTAGs can be written; before, the tag disturbed the answer while it saved a page
- PN532: OmniSpool notices when an NTAG refuses a write, for example without the password; before,
  protecting a tag stopped with an error
- PN532: genuine NXP NTAGs were reported as clones, their signature did not fit the buffer (not tested
  with a genuine one)
- A board that cannot read its firmware from the flash memory gets one clear message in the log
- Reader firmware 39: a break while a password is written to an NTAG no longer locks the tag with a
  password nobody knows (the break is not tested on a real tag)
- Tag passwords: after an interrupted password change or reset, every password the tag may have is
  tried, the factory one too; nothing is written if the new password cannot be noted
- Bambu Lab: dumps copied into the user data folder are found without an index
- Bambu Lab: dumps with invalid access bits, 13 of the shipped ones, are refused before the first
  write
- Bambu Lab: key B comes from the UID, too; clones of own scans are complete, and clones can be reset
  without their dump
- OpenPrintTag: writing a new spool also repairs a damaged area for the printer
- OpenPrintTag: the material type no longer stays when the next material of the filament list has none
- Filament list: 34 colors have a code with 8 digits, and the list does not tell which of them are the
  transparency; the form leaves the color code empty instead of writing a wrong color
- ICODE SLIX2: OpenPrintTag, `type5 write` and clones refuse a tag that does not tell whether a password
  protects it; the last two also refuse blocks a password protects (not tested with a real tag)
- Tag passwords: importing a file again no longer adds passwords that an earlier import renamed
- After a reset, OmniSpool forgets which password the tag had
- Reset of a magic tag whose block 0 claims another type: OmniSpool first checks, without writing, whether
  and with which key block 0 accepts writes, and refuses otherwise; the display keeps the password of the
  tag (tested with a simulated tag)
- Bambu Lab: after an interrupted clone, the link in the log resets the tag with its old or new UID, and
  the check before cloning tries the saved password of the tag
- The app and `omnispool-cli` report a reader that is in use on its own display (`busy`)

**2026-12-19**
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
- The firmware of 23 boards is part of the repository; CMake downloads missing libraries, so a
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
- Toolhead boards with an RP2040 (BTT, LDO, Mellow, MKS)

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
