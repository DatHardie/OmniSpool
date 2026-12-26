# Development

Rules for contributions: [CONTRIBUTING.md](../CONTRIBUTING.md). Build first:
[Building](building.md).

## Where things are

| Folder | Content |
|---|---|
| `src/core/` | Qt without windows: wrappers around `OmniSpoolCore`, input and output, what only the PC does. Shared by app and command line |
| `src/ui/`, `src/mainwindow.*` | The app: sidebar, one class per tab and dialog |
| `src/cli/` | `omnispool-cli`, [interface](CLI.md) |
| `firmware/OmniSpool/` | Reader firmware, one sketch for all boards |
| `firmware/libraries/` | Protocol constants, reader chip drivers, `OmniSpoolCore` (shared logic, plain C++17 without Qt), `OmniSpoolUpdate` (updates of ESP boards), `OmniSpoolDevice` (display boards, LVGL) |
| `firmware/images/` | Built firmware per board |
| `data/`, `tools/` | Filament database, Bambu dumps, OpenPrintTag tables, TigerTag products, and the scripts that make them; `tools/devicetexts.*`, `tools/devicefilaments.*`, `tools/deviceopenprinttag.*` and `tools/devicetigertag.*` make the tables of the device screens |
| `tests/` | Test programs, models of reader chips and tags |
| `translations/` | German translation |

## Layers

Every rule exists once. App, command line and display use the same one:

| Layer | Holds | Does not hold |
|---|---|---|
| `OmniSpoolCore` (`osc::`) | Tag formats and their limits, tag analysis, checks before writing, flows with their questions and texts, password rules, Spoolman | Input and output, timers, Qt, Arduino |
| `src/core/` | Qt wrappers, serial port, network connection and search, HTTP, files, keychain, processes; what only the PC does | A second version of a rule from `OmniSpoolCore`; widgets |
| `src/ui/`, `src/cli/` | Forms, dialogs, output | Tag rules, commands that write |
| `OmniSpoolDevice` (`osd::`) | Screens, sounds, storage of the board; `osd::Session` and the modes in `OsdMode.h` drive the flows | Tag rules |
| `OmniSpoolUpdate` (`osu::`) | Second firmware in the flash memory, download of firmware files, the TCP server with DNS-SD and login; the same code for all ESP boards. Wi-Fi of boards without a screen | Rules and texts, they are in `osc::release`, `OscOnline.h` and `OscAccess.h` |
| `firmware/OmniSpool/`, `OmniSpoolReaders` | Reader commands and chips; checks what it must refuse by itself | `OmniSpoolCore` for tag commands (8-bit boards cannot build it) |

A rule that app and command line share is in `OmniSpoolCore`, also when the display has no use for
it, such as the tag clone, the sector scan, the text reports of a tag, reading a TigerTag, the names
of steps for a status line and the tables of boards, readers and their pins. Such a part is wrapped in `#if OSC_FEATURE_...`
(`OscFeatures.h`): Arduino builds leave it out, and `update_device_texts` puts its texts behind the
same condition, so the image of a display carries neither. Switch the feature on before a display uses
the part. `src/core` keeps what needs the PC: refreshing the filament database, running the flashing
tools, the system keychain, own colors in the settings with the color hints from them
(`filamentcheck`), the JSON of the command line (`tagreport`, `tigertag`) and sending passwords to a
display. Still there, though app and command line share them: the NTAG details of `ntagread` and the
checks of password names in `passwordstore`.

A form may fill in or leave out a value from its own lists, such as a read material that does not fit
the filament type or the empty spool of the chosen weight; whether values fit and what a tag means, it
asks `OmniSpoolCore`.

`OmniSpoolCore` holds byte and text helpers,
NDEF, CBOR, MIFARE Classic, NTAG, NFC-V, the NXP signature check, HKDF, the Bambu Lab dump, OpenSpool,
OpenPrintTag, TigerTag with its signature and database, tag keys, tag identity, reader info, the tag analysis, magic card steps, the reset plan,
the write checks, the tag clone, the sector scan, the text reports, the boards and readers with their pins, the splitting of long reader commands, the reset itself, the export file
of tag passwords and what an import adds (the encryption is in `src/core/exportcrypto`, on the display
in `OsdKdf`), and the Spoolman requests; `src/core/ndef`, `mfc`,
`ntag`, `type5`, `BambuDump`, `openspool`, `openprinttag`, `tagkeys`, `tagidentity`,
`readerinfo`, `tagclone`, `hardware`, `tagreport` (which also builds the JSON of the command line), and `taganalysis` and `tagreset` are thin Qt wrappers, except
for the PC-only parts named above. A wrapper has a caller in `src`; what only tests need is in
`tests/qtcore.h`. The app loads the OpenPrintTag field
tables from `data/openprinttag.json` and hands them to the library as `osc::opt::Spec`.

Flows in the library do no input or output: `osc::Splitter` and `osc::Analyzer` return the next
command and take the reply. `ReaderConnection` sends and receives; `TagAnalyzer` also fetches
the saved passwords and shows the progress. `osc::gate` decides after the analysis whether a
mode may write, for `WriteGate`. `osc::Sequence` runs commands for `CommandSequence`,
`osc::tagreset::Job` for `TagResetJob`; `osc::tagreset::Flow` holds the order check, question, reset
and its texts for `TagResetFlow` and forgets the password of the tag; NFC-V tags it erases with
`osc::opt::WriteFlow`. `osc::mfcndef::Job` reads and writes NDEF on MIFARE
Classic for `MfcNdefJob`; `osc::openspool::ReadFlow` and `WriteFlow` are the OpenSpool modes
behind `OpenSpoolRead` and `OpenSpoolWrite`. `osc::bambu::ReadFlow` and `CloneFlow` are the
Bambu Lab modes behind `BambuRead`, which also keeps the dump, and `BambuClone`. `osc::opt::read` and
`osc::opt::WriteFlow` are the OpenPrintTag modes behind `OpenPrintTagRead` and `OpenPrintTagWrite`,
`osc::type5::WriteFlow` writes one NFC-V block for `Type5Write`, `osc::tigertag::read` judges a read tag for
`TigerTagRead`. `osc::tagclone::Flow` plans a clone,
asks and compares it for `TagCloneFlow`; `osc::sectorscan` checks the tag and builds the scan for
`SectorScan`. `osc::spoolman::Flow` finds, links,
moves and unlinks tags for `SpoolmanLink`; `SpoolmanClient` sends its HTTP requests. A flow asks its
host for the next step (`OscFlow.h`): send a command, ask a question, fetch a saved password,
run a job. Reader commands in the library are flat `osc::JsonObject`s. JSON is parsed outside
the library, which takes flat fields (`OscJson.h`); templates over the host's JSON type read the
reader's replies and the nested lists of Spoolman and the password export (`OscReaderJson.h`,
`OscSpoolmanJson.h`, `OscPasswordExportJson.h`).
The app converts its Qt types with `src/core/corebridge.h`.

On a display `osd::Session` analyses the tag, lets `osc::gate` decide and drives the flow of the
chosen mode; `osd::Reader` sends through `osc::Splitter`, `osd::Spoolman` drives
`osc::spoolman::Flow`. `tst_corelib` and `tst_coreflow` test the library, `tst_device*` the display.

Protocol between app and reader: [PROTOCOL.md](../firmware/PROTOCOL.md). Adding a board
or a reader chip: [firmware/README.md](../firmware/README.md). Research behind the decisions,
with sources: [tag formats](research/tag-formats.md),
[readers and controllers](research/readers-and-controllers.md).

## Tests

There are two levels: the required tests for every change, and everything else [before a release](#before-a-release).

```bash
ctest --test-dir build --output-on-failure -j 8
```

runs the required ones: all test programs, with simulated readers, tags and servers. They never touch your keychain, a
real reader or a real server. Two run only when you ask for them (`ctest` shows them as skipped), also under `ctest` if
these variables are set in your shell:

```bash
OMNISPOOL_TEST_KEYCHAIN=1 build/tests/tst_keychain
OMNISPOOL_TEST_PORT=/dev/ttyUSB0 build/tests/tst_hardware
```

- `tst_keychain` stores, reads and deletes a test entry in the system keychain.
- `tst_hardware` uses the app's window and the reader protocol at a real reader. It **writes to the tag on the reader**;
  with `OMNISPOOL_TEST_UID=<UID>` only to this one. Use a blank MIFARE Classic 1K/4K or a free NTAG. It never locks a tag.
  NTAGs get their content back; MIFARE Classic tags stay NDEF formatted. With `OMNISPOOL_TEST_SETTINGS=1` it also tries
  other reader settings on a board with an RC522 over SPI, which drives the pins they name.

A new test that needs no hardware is a required one. A new function that uses a reader or a server also gets a step in
`tests/release_round.py` or `tests/release_tests.py`; `tst_release` runs the rounds and the app's part of
`tst_hardware` with simulated tags.

### Before a release

`tests/release_tests.py` (Python 3.12 or newer) runs the required tests and all others. Without options it clones the
last commit into `build-release/`, builds and tests it there, builds the firmware of every board whose Arduino core is
installed. The rest it runs for what you name:

```bash
python3 tests/release_tests.py --reader /dev/ttyUSB0=04A1B2C3D4E5F6 --reader /dev/ttyACM0=3A1C6DAE \
    --spoolman http://127.0.0.1:7915 --keychain
```

| Option | What it does |
|---|---|
| `--reader PORT=UID` | **Writes this tag about 10 to 20 times** and leaves it empty: every format it can hold, with and without a password, with refused calls in between, through `omnispool-cli` and, over a serial port, the app's window (ICODE SLIX2: only `omnispool-cli`). The tag must be empty and open. Name each type of tag you have, also several for one reader: it asks for the next one. NTAG213/215/216, MIFARE Classic, with a Gen 2/CUID tag also a Bambu Lab clone, ICODE SLIX2; also `wifi:NAME` as the port |
| `--flash` | Flash the shipped firmware on these readers first |
| `--endurance N` | Also every format a tag holds N times in random order: write, read back, reset; e.g. 10 |
| `--settings` | Also try other reader settings; this drives the pins they name |
| `--spoolman URL` | Link, move, find and unlink on an **empty** Spoolman server; one with data is refused. For example `podman run --rm -p 127.0.0.1:7915:8000 ghcr.io/donkie/spoolman:0.27.1` |
| `--keychain` | `tst_keychain` with the system keychain |
| `--build build` | Use this build instead of a fresh clone |
| `-DNAME=VALUE` | For CMake, e.g. `-DCMAKE_PREFIX_PATH=<Qt install path>`; `-DOMNISPOOL_BUILD_FIRMWARE=ON` for boards without a shipped image (Uno R4) |

On Windows and macOS the round uses your OmniSpool settings, on Linux its own. It asks before it writes a tag, except
with `--yes`. Nothing permanent is ever confirmed: no lock, no capability container,
no FUID or UFUID tag. The only question of that kind it answers is `reset-unrecoverable`, for the Bambu Lab clone it wrote
itself. After a failure it removes the password, resets the tag and goes on with the next tag. If that is not possible, it
says `NOT CLEAN` and names what is needed by hand: the passwords, always the two in `release_round.py`, and block 0 of a
cloned tag. The summary, also in `build-release/summary.txt`, names what failed and what did not run. The exit code is 1 if
something failed. Enter the results in the [test status](test-status.md); hardware you do not have is no obstacle.

By hand: cloning between two tags, two tags side by side, a tag lifted while it is written, the sector scan, Wi-Fi
(joining, access password), updates by the running firmware over USB and Wi-Fi, sending passwords to a display board, and
the screen of the LCDWIKI ES3C40P.

### Notes on single tests

`tst_deviceui` draws the screens of the display boards with the firmware's LVGL and taps through
them, with an emulated reader.
`OMNISPOOL_DEVICE_SCREENSHOT_DIR=<folder>` writes every screen as PNG.

`tst_openprinttag` compares OmniSpool's OpenPrintTag data byte for byte with the test data of the
reference (`tests/openprinttag/`). With `OPT_DUMP_DIR=<folder>` it also writes its images for
other tag sizes there; check them with `utils/rec_info.py --validate --opt-check` of
[OpenPrintTag](https://github.com/prusa3d/OpenPrintTag), installed from its `requirements.txt`.

Environment variables, also honored by the programs:

| Variable | Purpose |
|---|---|
| `OMNISPOOL_NO_KEYCHAIN=1` | do not use the system keychain |
| `OMNISPOOL_BAMBU_DUMPS_DIR`, `OMNISPOOL_BAMBU_SCANS_DIR`, `OMNISPOOL_FILAMENT_DB` | other folders or file for the data |
| `OMNISPOOL_TIGERTAG_DATA`, `OMNISPOOL_TIGERTAG_DIR`, `OMNISPOOL_TIGERTAG_URL` | other folder of the shipped TigerTag data, of its update, other source |
| `OMNISPOOL_ESPTOOL`, `OMNISPOOL_AVRDUDE`, `OMNISPOOL_DFU_UTIL`, `OMNISPOOL_BOSSAC` | other flashing tools |
| `OMNISPOOL_FIRMWARE_DIR`, `OMNISPOOL_UF2_DRIVES` | other firmware folder, boot loader drive |

## After a change

| Changed | Command |
|---|---|
| Texts in the app | `cmake --build build --target update_translations`, then translate `translations/OmniSpool_de.ts` |
| Texts of `OmniSpoolCore` or the device screens, or a feature around them | as for the app, then `cmake --build build --target update_device_texts` (`tst_devicetexts` fails while the table is stale) |
| `data/filament_db.json` | `cmake --build build --target update_device_filaments` (`tst_devicefilaments` fails while the list is stale) |
| `data/openprinttag.json` | `cmake --build build --target update_device_openprinttag` (`tst_deviceopenprinttag` fails while the tables are stale) |
| `data/tigertag/` | `cmake --build build --target update_device_tigertag` (`tst_devicetigertag` fails while the names are stale) |
| User interface | `cmake --build build --target update_screenshots` |
| Device screens | `cmake --build build --target update_device_screenshots` |
| `FW_VERSION` | `cmake --build build --target update_firmware_images` (needs `-DOMNISPOOL_BUILD_FIRMWARE=ON` and all Arduino cores) |
| `FW_VERSION_<ID>` of a board image | `cmake --build build --target update_firmware_image_<id>` (needs `-DOMNISPOOL_BUILD_FIRMWARE=ON` and only that board's core) |

## Filament data and Bambu dumps

`data/` is generated from pinned commits of
[SpoolmanDB](https://github.com/Donkie/SpoolmanDB) (MIT), the
[Bambu-Lab-RFID-Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library) (GPL-3.0) and
[OpenPrintTag](https://github.com/prusa3d/OpenPrintTag) (MIT) and
[TigerTag-RFID-Guide](https://github.com/TigerTag-Project/TigerTag-RFID-Guide) (CC0-1.0, `database/`); never edit
it by hand, except the source list `data/sources.json`. Python 3.12
or newer, with [PyYAML](https://pyyaml.org/) for the OpenPrintTag source and `tst_sources`. The
OpenPrintTag tables are built into the program; rebuild after an update. After a new OpenPrintTag commit compare the
vectors in `tests/openprinttag/` with `tests/encode_decode` of the source by hand.

`data/tigertag/` has an `index.tsv` with the names, the date and the checksums of the source files, and one file per
brand. `osc::tigerdb` reads them; its `Update` makes the same files from the source on the PC and on the display
(`tst_tigertagdb` compares both ways with `tests/tigertag/`).

```bash
python tools/update_sources.py               # from the pinned commits
python tools/update_sources.py --bump        # move to the newest commits first
python tools/update_sources.py --only bambu  # one source only
python tools/update_sources.py --source-dir spoolmandb=PATH  # local copy, labelled as such
python tests/tst_sources.py                  # test the parsers
```
