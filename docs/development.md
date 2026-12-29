# Development

Rules for contributions: [CONTRIBUTING.md](../CONTRIBUTING.md). Build first:
[Building](building.md).

## Where things are

- `src/core/`: Qt without windows. Wrappers around `OmniSpoolCore`, input and output, what only the PC does.
  Shared by app and command line.
- `src/ui/`, `src/mainwindow.*`: the app. Sidebar, one class per tab and dialog.
- `src/cli/`: `omnispool-cli`, [interface](CLI.md).
- `firmware/OmniSpool/`: reader firmware, one sketch for all boards.
- `firmware/libraries/`: protocol constants, reader chip drivers and
  - `OmniSpoolCore`: shared logic, plain C++17 without Qt
  - `OmniSpoolUpdate`: updates of ESP boards
  - `OmniSpoolDevice`: display boards, LVGL
- `firmware/images/`: built firmware per board.
- `data/`: filament databases, Bambu dumps, OpenPrintTag tables, TigerTag products.
- `tools/`: the scripts that make this data. `tools/devicetexts.*`, `tools/devicefilaments.*`,
  `tools/deviceopenprinttag.*` and `tools/devicetigertag.*` make the tables of the device screens.
- `tests/`: test programs, models of reader chips and tags.
- `translations/`: German translation.

## Layers

Every rule exists once. App, command line and display use the same one:

- **`OmniSpoolCore` (`osc::`)**
  - Holds: tag formats and their limits, tag analysis, checks before writing, flows with their questions and texts,
    password rules, Spoolman.
  - Does not hold: input and output, timers, Qt, Arduino.
- **`src/core/`**
  - Holds: Qt wrappers, serial port, network connection and search, HTTP, files, keychain, processes; what only the
    PC does.
  - Does not hold: a second version of a rule from `OmniSpoolCore`, widgets.
- **`src/ui/`, `src/cli/`**
  - Hold: forms, dialogs, output.
  - Do not hold: tag rules, commands that write.
- **`OmniSpoolDevice` (`osd::`)**
  - Holds: screens, sounds, storage of the board. `osd::Session` and the modes in `OsdMode.h` drive the flows.
  - Does not hold: tag rules.
- **`OmniSpoolUpdate` (`osu::`)**, the same code for all ESP boards
  - Holds: second firmware in the flash memory, download of firmware files, the TCP server with DNS-SD and login,
    Wi-Fi of boards without a screen.
  - Does not hold: rules and texts. They are in `osc::release`, `OscOnline.h` and `OscAccess.h`.
- **`firmware/OmniSpool/`, `OmniSpoolReaders`**
  - Hold: reader commands and chips. The firmware checks what it must refuse by itself.
  - Do not hold: `OmniSpoolCore` for tag commands (8-bit boards cannot build it).

A rule that app and command line share is in `OmniSpoolCore`, also when the display has no use for
it, such as the tag clone, the sector scan, the text reports of a tag, reading a TigerTag, the names
of steps for a status line and the tables of boards, readers and their pins. Such a part is wrapped in `#if OSC_FEATURE_...`
(`OscFeatures.h`): Arduino builds leave it out, and `update_device_texts` puts its texts behind the
same condition, so the image of a display carries neither. Switch the feature on before a display uses
the part. A text that only a status line shows is marked with `OSC_STEP` instead of `OSC_TR`. `src/core` keeps what needs the PC: loading the databases and sending them to a display, running the flashing
tools, the system keychain, own colors in the settings with the color hints from them
(`filamentcheck`), the JSON of the command line (`tagreport`, `tigertag`) and sending passwords and
the Spoolman server to a display.

A form may fill in or leave out a value from its own lists, such as a read material that does not fit
the filament type or the empty spool of the chosen weight; whether values fit and what a tag means, it
asks `OmniSpoolCore`.

`src/core` wraps the parts of `OmniSpoolCore` for Qt, mostly under the same name: `tigertag` for `OscTigerTag`. A
wrapper has a caller in `src`; what only tests need is in `tests/qtcore.h`. The app converts its Qt types with
`src/core/corebridge.h`, loads the OpenPrintTag field tables from `data/openprinttag.json` and hands them to the
library as `osc::opt::Spec`.

Flows in the library do no input or output. A flow asks its host for the next step (`OscFlow.h`): send a command, ask a
question, fetch a saved password, run a job. In the app and the command line a Qt class drives it: `TigerTagWrite`
drives `osc::tigertag::WriteFlow`. `ReaderConnection` sends the commands and receives the replies, `SpoolmanClient` does
the same for the HTTP requests of `osc::spoolman::Flow`. Before a write, `WriteGate` runs the tag analysis
(`TagAnalyzer` around `osc::Analyzer`) and lets `osc::gate` decide whether the mode may write.

Reader commands in the library are flat `osc::JsonObject`s. JSON is parsed outside
the library, which takes flat fields (`OscJson.h`); templates over the host's JSON type read the
reader's replies and the nested lists of Spoolman and the password export (`OscReaderJson.h`,
`OscSpoolmanJson.h`, `OscPasswordExportJson.h`).

On a display `osd::Session` analyses the tag, lets `osc::gate` decide and drives the flow of the
chosen mode; `osd::Reader` sends through `osc::Splitter`, `osd::Spoolman` drives
`osc::spoolman::Flow`. `tst_corelib` and `tst_coreflow` test the library, `tst_device*` the display.

### Display boards

`OmniSpoolDevice` has three parts: `src/session` (modes, tag watch, processes; no input or output), `src/ui` (screens)
and `src/port` (the board). All are tested on the PC by `tst_device*`, `src/port` on imitations of ESP-IDF.

- LVGL runs in its own task on core 0 and allocates from PSRAM (`OsdMemory.cpp`); the draw buffers stay in internal RAM.
  Its `extras/lv_conf.h` goes next to LVGL, which `cmake/firmware.cmake` downloads together with the font Noto Sans
  (library `OmniSpoolFont`, drawn by LVGL's TinyTTF) for the boards in `_fw_display_ids`.
- The screens send protocol commands like the PC, over `OsdLink`, a third input of the sketch.
- Requests to Spoolman (`OsdHttp.cpp`), updates (`OsdOta.cpp`) and the download of databases (`OsdDataLoad.cpp`)
  run in tasks of their own. `OscJsonList` cuts long lists into elements, so that only one is in memory.
- HTTPS uses the certificate bundle of ESP-IDF; requests to Spoolman also `/OmniSpool/ca.pem` of the card, read once per
  action. If no authority matches, they try again with the bundle alone, for cross-signed roots.
- Secrets are encrypted (`OsdVault.cpp`) in the NVS name space `osd_secrets`; the key is a file on the microSD card.
- The compiler flag `-DOSD_SCRIPT` makes a test build: the PC taps by command
  ([how](#screens-of-a-real-display-board)).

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

`tst_sketch`, `tst_sketchnet` and `tst_sketchdisplay` (the last two not with MSVC) run the unchanged `OmniSpool.ino` as Pico, as
ESP32 and as display board (`pwdsave` and `spoolsave` only) on the board simulated in `tests/arduino/`: requests go in
as lines, and models of chips, web server and apps are behind the real bus and network code. Timing on real hardware,
joining a real Wi-Fi network and the code for ESP8266 and AVR boards are not covered.

A new test that needs no hardware is a required one. A new function that uses a reader or a server also gets a step in
`tests/release_round.py` or `tests/release_tests.py`, or, if a person is needed, a word under "By hand" below;
`tst_release` runs the rounds, the app's part of `tst_hardware` and the Spoolman steps with simulated tags and servers.

### Before a release

`tests/release_tests.py` (Python 3.12 or newer) runs the required tests and those with real readers, tags and
servers, except what is left [by hand](#by-hand). Without options it clones the last commit into `build-release/`,
builds and tests it there, builds the firmware of every board whose Arduino core is installed. On Linux, with `arduino-cli` and all
cores in the versions of `cmake/firmware.cmake` it also compares this firmware with `firmware/images`, byte for byte
(`images` in the summary): a difference means that the images are older than the sources. The rest it runs for what
you name:

```bash
python3 tests/release_tests.py --reader /dev/ttyUSB0=04A1B2C3D4E5F6 --reader /dev/ttyACM0=3A1C6DAE \
    --spoolman http://127.0.0.1:7915 --keychain
```

What to test:

- `--reader PORT=UID`: **writes this tag about 10 to 20 times** and leaves it empty. The tag must be empty and open.
  - It tries every format the tag can hold, with and without a password, with refused calls in between.
  - It uses `omnispool-cli` and, over a serial port, the app's window (ICODE SLIX2: only `omnispool-cli`).
  - Tags: NTAG213/215/216, MIFARE Classic, ICODE SLIX2; with a Gen 2/CUID tag also a Bambu Lab clone.
  - Name each type of tag you have, also several for one reader: it asks for the next one.
  - The port can also be `wifi:NAME`.
- `--flash`: flash the shipped firmware on these readers first.
- `--endurance N`: also every format a tag holds N times in random order: write, read back, reset; e.g. 10.
- `--settings`: also try other reader settings; this drives the pins they name.
- `--spoolman URL`: link, move, find and unlink on an **empty** Spoolman server; one with data is refused. For example
  `podman run --rm -p 127.0.0.1:7915:8000 ghcr.io/donkie/spoolman:0.27.1`.
- `--keychain`: `tst_keychain` with the system keychain.

How it runs:

- `--build build`: use this build instead of a fresh clone.
- `--skip tests`, `--skip firmware`: leave this part out.
- `--output FOLDER`: for the clone, the build and all results instead of `build-release`. A folder of an earlier run is
  emptied first, any other must be empty.
- `-j N`: build and test jobs at once, at most 4 for the firmware; without it one per core.
- `--yes`: write the tags without asking.
- `-DNAME=VALUE`: for CMake, e.g. `-DCMAKE_PREFIX_PATH=<Qt install path>`; `-DOMNISPOOL_BUILD_FIRMWARE=ON` for boards
  without a shipped image (Uno R4).

The round uses settings of its own and the firmware, data and flashing tools of the build (without them those in
`PATH`), not yours. It asks before it writes a tag, except with `--yes`. Nothing permanent is ever confirmed: no lock, no capability container,
no FUID or UFUID tag, no writing over a signed TigerTag+. The only question of that kind it answers is `reset-unrecoverable`, for the Bambu Lab clone it wrote
itself. After a failure it removes the password, resets the tag and goes on with the next tag. If that is not possible, it
says `NOT CLEAN` and names what is needed by hand: the passwords, always the two in `release_round.py`, and block 0 of a
cloned tag. The summary, also in `build-release/summary.txt`, names what failed and what did not run. The exit code is 1 if
something failed. Update firmware and date in the [test status](test-status.md), without a log of the test; hardware you do not have is no obstacle.

#### By hand

Not in `release_tests.py`: cloning between two tags, two tags side by side, a tag lifted while it is written, the
sector scan, Wi-Fi (joining, access password), updates by the running firmware over USB and Wi-Fi, sending passwords and
the Spoolman server to a display board, and the screen of the LCDWIKI ES3C40P.

### Screens of a real display board

`tests/device_script.py` (Linux or macOS) taps on the screens of a board and reads their state. It needs a
**test build, never to be shipped**. With the LVGL libraries that CMake prepares in your build folder:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default,PSRAM=opi,FlashSize=16M,FlashMode=qio \
    --build-property "compiler.cpp.extra_flags=-DOMNISPOOL_BOARD_ES3C40P -DOSD_SCRIPT" \
    --build-property build.partitions=default_16MB --build-property upload.maximum_size=6553600 \
    --libraries firmware/libraries --libraries build/libraries-download/lvgl-*/unpack \
    --output-dir build/device-script firmware/OmniSpool
build/omnispool-cli --port /dev/ttyACM0 firmware flash --board esp32s3_lcdwiki_es3c40p \
    --file build/device-script/OmniSpool.ino.merged.bin
python3 tests/device_script.py /dev/ttyACM0 "tap 292 56" "wait 5 page=2" state
```

- Every command prints its answer; the first failure ends the script with exit code 1. Without commands on the command
  line it takes them from the standard input, one per line. `--help` names its own commands, the comment in
  `firmware/libraries/OmniSpoolDevice/src/port/OsdScript.inc` those of the board.
- X goes to 319, Y to 479. The numbers of `page`, `tag` and `state` are the positions in `Ui::Page`, `View::Tag` and
  `View::State`. A tap within 0.4 seconds after a new screen does nothing: use `pause 1`.
- **A tap writes, resets or locks the tag on the reader** as a finger does. With `--reader /dev/ttyUSB0` another board
  answers the screens; then it is the tag there. `sd` commands change files on the card; `sd pw clear` deletes the tag
  passwords saved on the board.
- Afterwards flash the shipped firmware again: `firmware flash` without `--file`.

### Notes on single tests

`tst_deviceport` and `tst_devicescript` run the ESP32 layer of the display boards (`src/port`) on imitations of ESP-IDF,
FreeRTOS and Arduino (`tests/fakeesp.h`), on Linux and macOS. They show errors in its logic, not in timing, memory or wiring.
`tst_devicescript` also runs `device_script.py`.

`tst_deviceui` draws the screens of the display boards with the firmware's LVGL and taps through
them, with an emulated reader.
`OMNISPOOL_DEVICE_SCREENSHOT_DIR=<folder>` writes every screen as PNG.

`tst_screenshots` draws the pictures of `docs/screenshots`. German ones in another folder:

```bash
OMNISPOOL_UPDATE_SCREENSHOTS=1 OMNISPOOL_SCREENSHOT_LANG=de OMNISPOOL_SCREENSHOT_DIR=<folder> ctest --test-dir build -R tst_screenshots
```

`tst_openprinttag` compares OmniSpool's OpenPrintTag data byte for byte with the test data of the
reference (`tests/openprinttag/`). With `OPT_DUMP_DIR=<folder>` it also writes its images for
other tag sizes there; check them with `utils/rec_info.py --validate --opt-check` of
[OpenPrintTag](https://github.com/prusa3d/OpenPrintTag), installed from its `requirements.txt`.

Environment variables, also honored by the programs:

- `OMNISPOOL_NO_KEYCHAIN=1`: do not use the system keychain.
- `OMNISPOOL_SETTINGS_DIR`: other folder for the settings, only `omnispool-cli`.
- `OMNISPOOL_FILAMENT_DB`, `OMNISPOOL_OPENPRINTTAG_DB`, `OMNISPOOL_BAMBU_DUMPS`: other data files; updates overwrite them.
- `OMNISPOOL_BAMBU_SCANS_DIR`: other folder of the own scans.
- `OMNISPOOL_DATA_URL`: load the databases from this copy of the branch `data`.
- `OMNISPOOL_PROJECTS_URL`: this server in place of those of the original projects, for the files a display gets;
  without `OMNISPOOL_DATA_URL` also for the databases of the programs.
- `OMNISPOOL_ORIGINALS_DIR`: other folder of the files a display gets.
- `OMNISPOOL_TIGERTAG_DATA`: other folder of the shipped TigerTag data.
- `OMNISPOOL_TIGERTAG_DIR`: other folder of its update.
- `OMNISPOOL_ESPTOOL`, `OMNISPOOL_AVRDUDE`, `OMNISPOOL_DFU_UTIL`, `OMNISPOOL_BOSSAC`: other flashing tools.
- `OMNISPOOL_FIRMWARE_DIR`: other firmware folder.
- `OMNISPOOL_UF2_DRIVES`: other boot loader drive.

## After a change

Run `cmake --build build --target <target>`:

| Changed | Target |
|---|---|
| Texts in the app | `update_translations` |
| Texts of `OmniSpoolCore` or the device screens | `update_device_texts` |
| `data/filament_db.json` | `update_device_filaments` |
| `data/openprinttag.json` | `update_device_openprinttag` |
| `data/tigertag/` | `update_device_tigertag` |
| User interface | `update_screenshots` |
| Device screens | `update_device_screenshots` |
| `FW_VERSION` | `update_firmware_images` |
| `FW_VERSION_<ID>` of a board image | `update_firmware_image_<id>` |

- **Texts in the app**: then translate `translations/OmniSpool_de.ts`.
- **Texts of `OmniSpoolCore` or the device screens**, or a feature around them: first the steps for the app, then
  `update_device_texts`.
- **Stale tables**: `tst_devicetexts`, `tst_devicefilaments`, `tst_deviceopenprinttag` and `tst_devicetigertag` fail
  until you run their target.
- **`FW_VERSION`** needs `-DOMNISPOOL_BUILD_FIRMWARE=ON` and the Arduino cores of all shipped images.
- **`FW_VERSION_<ID>`** needs `-DOMNISPOOL_BUILD_FIRMWARE=ON` and only that board's core.

## Filament data and Bambu dumps

`data/` is generated from pinned commits of
[SpoolmanDB](https://github.com/Donkie/SpoolmanDB), the
[Bambu-Lab-RFID-Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library),
[OpenPrintTag](https://github.com/prusa3d/OpenPrintTag), the
[OpenPrintTag Material Database](https://github.com/OpenPrintTag/openprinttag-database) and
[TigerTag-RFID-Guide](https://github.com/TigerTag-Project/TigerTag-RFID-Guide) (`database/`), licenses in [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md); never edit
it by hand, except the source list `data/sources.json`. Python 3.12
or newer, with [PyYAML](https://pyyaml.org/) for the two OpenPrintTag sources and `tst_sources`. The
OpenPrintTag tables are built into the program; rebuild after an update. After a new OpenPrintTag commit compare the
vectors in `tests/openprinttag/` with `tests/encode_decode` of the source by hand.

`data/bambu_dumps.bin` holds all dumps: a head, the index as JSON and 1024 bytes per dump, sorted by UID
(`OscBambuPack.h`). Keys that follow from the UID are 00 there; `Dump::addDerivedKeys()` puts them back.

`data/tigertag/` has an `index.tsv` with the names, the date and the checksums of the source files, and one file per
brand. `osc::tigerdb` reads them; its `Update` makes the same files from the source
(`tst_tigertagdb` compares both ways with `tests/tigertag/`). It is used only with `OMNISPOOL_DATA_FROM_ORIGIN`, see
[Downloads](#downloads).

```bash
python tools/update_sources.py               # from the pinned commits
python tools/update_sources.py --bump        # move to the newest commits first
python tools/update_sources.py --only bambu  # one source only
python tools/update_sources.py --source-dir spoolmandb=PATH  # local copy, labelled as such
python tests/tst_sources.py                  # test the parsers
```

### Downloads

App and `omnispool-cli` load the data from the branch `data` of this repository.
`.github/workflows/data.yml` renews the branch every day: it takes the newest commits of the sources, runs
`tools/update_sources.py` and `tools/pack_data.py`, and replaces the branch by one new commit if something changed.
`data/` in `main` stays as pinned.

- `index.json`: name, date, size and SHA-256 of each file. `osc::database::Update` reads it, checks and stores.
- One file per database, a zlib stream; the files of `data/tigertag/` are packed into one. The files of the index
  before stay for one round, because GitHub serves old copies for some minutes.

The format of the index only grows: every released program reads it.

Built with `OMNISPOOL_DATA_FROM_ORIGIN`, they load from the original projects and convert the data themselves. Both ways
store the same files: `tst_databases` and `tst_sources` compare them with `tests/projects/expected`.

### Files for displays

A display uses the files of the original projects unchanged. It loads them over Wi-Fi, or the app loads and sends them
(`OriginalsUpdate`, `DatabaseSender`), both with `osc::originals::Update`:

- **OpenSpool, OpenPrintTag**: the first time the archive of the project, later the changed files with
  [Git's protocol](https://git-scm.com/docs/gitprotocol-v2)
- **Bambu Lab**: the `*-dump.bin` with Git's protocol
- **TigerTag**: single files, stored as compressed as the server sends them

Except in an archive, every file is checked against its Git id. Each database has two files, the same on card and PC
(`OscOriginals.h`):

- `<name>.data`: a head with a random id, then the contents one after another. An update only appends; when more than
  half of it is out of date, it starts a new file.
- `<name>.index`: the id of its data file, commit and date, then folder, name, position, size and Git id of every
  file, and for Bambu Lab the UIDs. It is written last and ends with a SHA-1. After an interrupted load it is marked
  incomplete, and the next load goes on from there; only an archive starts again.

`osc::originals::Reader` reads both as `osc::Files`. `osc::makers`, `osc::tigerdb` and `osc::bambu::DumpTree` make the
lists of the screens from them.
