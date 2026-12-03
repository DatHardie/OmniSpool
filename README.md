# OmniSpool

OmniSpool reads and writes the RFID/NFC tags on 3D-printing filament spools.
It is a Qt 6 desktop program plus firmware for a small USB reader (currently
an ESP8266 with an RC522 module).

![OmniSpool main window](docs/screenshots/main-window.png)

> **Status:** early development, version 0.0.1. Formats, protocol and UI can
> still change. Planned work is listed in [ROADMAP.md](ROADMAP.md).

## Contents

- [What it does](#what-it-does)
- [Supported tags](#supported-tags)
- [Hardware](#hardware)
- [Getting started](#getting-started)
- [Using OmniSpool](#using-omnispool)
- [Building](#building)
- [Tests](#tests)
- [Data sources](#data-sources)
- [Project layout](#project-layout)
- [Contributing](#contributing)
- [License](#license)

## What it does

Each tag system has its own tab:

| Tab | What it does | State |
|-----|--------------|-------|
| **OpenSpool** | Writes and reads filament data in the [OpenSpool](https://github.com/spuder/OpenSpool) format (JSON as an NDEF record). Optional write protection by password or permanent lock. | works |
| **Bambu Lab** | Reads original Bambu Lab tags; writes a clone of a known tag onto a Magic CUID Gen 2 card. | works |
| **Diagnostics** | Sector scan of MIFARE Classic tags, NTAG details, ping, key derivation, raw console. | works, more planned |
| **Spoolman** | Links a tag's UID to a spool on a [Spoolman](https://github.com/Donkie/Spoolman) server. | planned |
| **OpenPrintTag** | [OpenPrintTag](https://openprinttag.org) tags (NFC-V). Needs a different reader. | planned |

The filament choices come from the open
[SpoolmanDB](https://github.com/Donkie/SpoolmanDB) (87 manufacturers, with
print temperatures, spool weights and diameters where available). The Bambu
Lab tab uses a collection of 9536 original tag dumps. Both are shipped in
`data/`, see [Data sources](#data-sources).

The interface is English; *Language → Deutsch* switches to German (after a
restart). By default the system language is used.

## Supported tags

The RC522 reads ISO/IEC 14443-A tags. What a tag can be used for depends on
the mode:

| Tag | OpenSpool | Bambu Lab | Diagnostics |
|-----|-----------|-----------|-------------|
| NTAG215, NTAG216 | ✅ read, write, protect | – | ✅ NTAG details |
| NTAG213 | ✅ if the data fits (144 bytes) | – | ✅ NTAG details |
| Bambu Lab original (MIFARE Classic 1K, FM11RF08S) | – | ✅ read (write never, see below) | ✅ sector scan |
| Magic CUID Gen 2 (MIFARE Classic 1K, UID writable) | – | ✅ clone target | ✅ sector scan |
| Plain MIFARE Classic 1K/4K (UID fixed) | – | – | ✅ sector scan |
| NFC-V / ISO 15693 (OpenPrintTag) | – | – | needs PN5180 or PN7150 (planned) |

Tags that do not suit a mode are rejected with an error message, for example
"Not an NTAG213/215/216 tag". Supporting every tag that technically fits a
mode (for example OpenSpool on MIFARE Classic) is planned, see
[ROADMAP.md](ROADMAP.md).

## Hardware

Working today: **ESP8266 (Wemos/LOLIN D1 mini)** with an **RC522
(MFRC522, SPI)** module, connected over USB. The sidebar already lists
further microcontrollers (ESP32, ESP32-C3/S3, Raspberry Pi Pico, Arduino
Uno/Nano) and readers (PN532, PN5180, PN7150, ACR122U, Proxmark3 Easy,
Chameleon Ultra) as *planned*.

Wiring D1 mini ↔ RC522:

| D1 mini | RC522 | Note |
|---------|-------|------|
| D5 (GPIO14, SCK) | SCK | |
| D6 (GPIO12, MISO) | MISO | |
| D7 (GPIO13, MOSI) | MOSI | |
| D8 (GPIO15) | SDA (SS) | boot pin, must be LOW at power-up |
| D3 (GPIO0) | RST | boot pin, must be HIGH at power-up |
| 3V3 | 3.3V | **never 5 V** |
| GND | GND | |

## Getting started

### 1. Flash the firmware

With [arduino-cli](https://arduino.github.io/arduino-cli/) (tested with
ESP8266 core 3.1.2, MFRC522 1.4.12, ArduinoJson 7.4.3):

```bash
arduino-cli core install esp8266:esp8266 --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli lib install MFRC522 ArduinoJson
arduino-cli compile --fqbn esp8266:esp8266:d1_mini --libraries firmware/libraries firmware/esp8266/OmniSpool
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp8266:esp8266:d1_mini --libraries firmware/libraries firmware/esp8266/OmniSpool
```

On Windows use the COM port (e.g. `-p COM3`). In the Arduino IDE, install the
ESP8266 board package and both libraries, copy `firmware/libraries/OmniSpoolProtocol`
into your sketchbook's `libraries` folder, open
`firmware/esp8266/OmniSpool/OmniSpool.ino` and upload with the board
"LOLIN(WEMOS) D1 R2 & mini". Flashing from the app is planned.

### 2. Build the program

See [Building](#building). There are no prebuilt binaries yet.

### 3. Connect

Pick the serial port in the sidebar and click **Connect**. About 1.5 s later
OmniSpool checks the reader with a ping and logs *Reader ready (device,
firmware version)*; if the reader announces itself first, the ping is
skipped. An older firmware is reported in the log with a request to flash
the current one; it keeps working with the functions it has. With firmware
11 (protocol 3) long actions show their progress in the status bar.

Linux: serial ports belong to the group `uucp` (Arch) or `dialout`
(Debian/Ubuntu). Either join that group or give the logged-in user access
with a udev rule, e.g. for the CH340 of the D1 mini in
`/etc/udev/rules.d/70-omnispool-ch340.rules`:

```
SUBSYSTEM=="tty", ATTRS{idVendor}=="1a86", ATTRS{idProduct}=="7523", TAG+="uaccess"
```

## Using OmniSpool

### OpenSpool

![OpenSpool tab](docs/screenshots/openspool.png)

1. Pick **brand**, **material** and **color** from SpoolmanDB or type them.
   OmniSpool fills in the Bambu filament **type** (e.g. `PETG`, `PA-CF`), the
   color code and the **nozzle temperatures**; all fields can be changed.
2. The preview shows the exact JSON and its size, and which NTAG types it
   fits on.
3. Choose the **write protection** and click **Write tag**.

Written fields: `protocol` (`openspool`), `version` (`1.0`), `type`,
`color_hex` (6 digits, without `#`), `brand`, `min_temp`, `max_temp`, and,
if filled in, `color_name`, `weight` (whole grams), `diameter` (mm) and
`note`. Values are written as strings, like the example in the OpenSpool
specification. Known readers ignore the extra fields; the Snapmaker U1
extended firmware also uses `weight` and `diameter`. Temperatures come from
SpoolmanDB (a single value gives min = max); without data, a default for the
filament type is used.

An NTAG213 holds 144 bytes of NDEF data. The required fields alone already
need 148 bytes with the brand "Generic", so OpenSpool data usually needs an
NTAG215 (496 bytes) or NTAG216 (872 bytes). The OpenSpool project itself
lists only NTAG215/216 as supported.

**Read tag** fills the form from a tag. Tags with other content are
rejected.

#### Write protection and passwords

| Choice | Effect | Reversible |
|--------|--------|------------|
| None | Tag stays writable. Removes an existing password (the password is needed for that). | – |
| Password | 4-byte NTAG password (`PWD_AUTH`). Reading stays open, writing needs the password. | yes |
| Lock permanently | Sets the lock bits. The tag can never be written again. OmniSpool asks for confirmation. | **no** |

Passwords have a name and are generated randomly or entered as 8 hex
characters. With **Remember**, a password is stored in the system keychain
(Secret Service/KWallet, Windows Credential Manager, macOS Keychain) and the
tag's UID is linked to it, so the next write to that tag picks it
automatically. Without it, the password is kept only until OmniSpool is
closed.

**Passwords → Export / Import** saves the remembered passwords to an
encrypted file (Argon2id key derivation, XChaCha20-Poly1305; passphrase of at
least 8 characters) and reads them back. Import only adds entries: if a name
already exists, the imported entry gets a suffix such as ` (2)`. There is no
plain-text export.

### Bambu Lab

![Bambu Lab tab](docs/screenshots/bambu.png)

Original Bambu Lab tags (FM11RF08S) use keys derived from the UID. The
derivation (HKDF-SHA256) is public
([Bambu Research Group RFID Tag Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide))
and implemented in the firmware, so the RC522 can read original tags.

- **Read Bambu tag** reads all 64 blocks, shows material and name and saves
  the dump to `data/bambu_dumps/<UID>.json` next to the program. Own dumps
  are added to the dump index and kept when the database is updated.
- **Write clone to Magic CUID Gen2 card** takes one random dump of the
  selected filament/color (e.g. one of 446 for *PLA Basic / Black*) and
  writes it completely, including UID and keys, onto a blank Magic CUID
  Gen 2 card. The card then behaves like the original. Gen 1a cards do not
  work (the AMS detects them via command 0x40). Writing onto a real Magic
  CUID card is **not tested** yet.

**Original tags and finished clones cannot be written.** Their sector
trailers carry the access bytes `87 87 87` ("read with key A/B, write
never"). Custom data would also fail the AMS's RSA signature check; only
genuine dumps stay valid.

### Diagnostics

![Diagnostics tab](docs/screenshots/diagnostics.png)

- **Sector scan** shows for every MIFARE Classic sector which key works and
  whether it can be read and written. A factory-new tag shows key
  `FFFFFFFFFFFF` (A), read and write for all sectors.
- **NTAG details** shows type, UID, capability container, lock bytes,
  password configuration (AUTH0, ACCESS), the NDEF records and a hex dump.
- **Device** pings the reader or derives the Bambu keys for a UID;
  **Raw console** sends protocol lines by hand
  ([firmware/PROTOCOL.md](firmware/PROTOCOL.md)).

## Building

Requirements: CMake 3.16 or newer and Qt 6.7 or newer (Core, Gui, Widgets,
Network, SerialPort, LinguistTools, Test).

Optional libraries, used when found (CMake prints which ones it uses):

| Library | For | Without it |
|---------|-----|------------|
| [QtKeychain](https://github.com/frankosterfeld/qtkeychain) (Qt 6 build, `Qt6Keychain`) | remembering NTAG passwords in the system keychain | passwords only until OmniSpool is closed |
| [libsodium](https://libsodium.org) 1.0.13 or newer | encrypted export/import of the passwords | export/import disabled |

Packages: Arch `qtkeychain-qt6 libsodium`, Debian/Ubuntu `qtkeychain-qt6-dev
libsodium-dev`, Homebrew `qtkeychain libsodium`. For Windows, libsodium
publishes prebuilt MinGW and MSVC packages. Turn them off with
`-DOMNISPOOL_WITH_KEYCHAIN=OFF` or `-DOMNISPOOL_WITH_SODIUM=OFF`.

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt install path>
cmake --build build
ctest --test-dir build --output-on-failure
```

The build copies `data/` next to the program. On Windows, run
`windeployqt build\OmniSpool.exe` once so the Qt DLLs are found.

Platforms: OmniSpool targets Windows, Linux and macOS, including ARM. This
version was built and tested on Linux x86_64 (Qt 6.12.1, GCC 16). Windows,
macOS and ARM: **not tested** with this version.

## Tests

`ctest` runs all Qt Test programs. They never touch the system keychain
(`OMNISPOOL_NO_KEYCHAIN=1`; the program honors it too) and never a real
reader. Two programs run only on request:

```bash
OMNISPOOL_TEST_KEYCHAIN=1 build/tests/tst_keychain
OMNISPOOL_TEST_PORT=/dev/ttyUSB0 build/tests/tst_hardware
```

- `tst_keychain` stores, reads and deletes a test entry in the real system
  keychain.
- `tst_hardware` needs firmware 11. It checks the protocol 3 frame
  (capabilities, `id` echo, options, error codes) with any tag or none. The
  NTAG tests need a free NTAG215/216 on the reader for about a minute. They
  write OpenSpool data, set and remove the password `11223344` and restore
  the original content; they never lock the tag. They skip locked,
  password-protected, NTAG213 and non-NTAG tags.

The screenshots in this README are rendered by `tst_screenshots`. After UI
changes, update them with:

```bash
cmake --build build --target update_screenshots
```

## Data sources

`data/sources.json` pins every external source to a commit.
`tools/update_sources.py` downloads that commit (only `.json` files, cached
in `.cache/`) and runs the matching parser in `tools/parsers/`, which writes
the compact data into `data/`. Python 3.12 or newer, no extra packages.

```bash
python tools/update_sources.py               # regenerate data/ from the pinned commits
python tools/update_sources.py --bump        # move all sources to their newest commit first
python tools/update_sources.py --only bambu  # one source only
```

| Source | Data | License |
|--------|------|---------|
| [SpoolmanDB](https://github.com/Donkie/SpoolmanDB) | `data/filament_db.json` | MIT |
| [Bambu-Lab-RFID-Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library) | `data/bambu_dumps/` | GPL-3.0 |

The OpenSpool tab can also load the newest SpoolmanDB directly from the web
(*Load SpoolmanDB from the web*); that is independent of `data/sources.json`.

## Project layout

```
OmniSpool/
├── CMakeLists.txt              Qt project, version number (project VERSION)
├── src/
│   ├── main.cpp                Application setup, translator
│   ├── mainwindow.*            Sidebar, tabs, log, menus
│   ├── core/                   No widgets
│   │   ├── readerconnection.*  Line-based JSON protocol, any QIODevice
│   │   ├── protocol.h          Access to the shared protocol constants
│   │   ├── ndef.*, ntag.*      NDEF messages, NTAG memory layout
│   │   ├── openspool.*         OpenSpool format
│   │   ├── passwordstore.*     NTAG passwords, UID mapping, export/import
│   │   ├── secretbackend.*     System keychain (QtKeychain) or memory
│   │   ├── exportcrypto.*      Encryption of the export (libsodium)
│   │   ├── filamentdb.*        Filament database (SpoolmanDB)
│   │   ├── bambudumpstore.*    Bambu dump folder and index
│   │   ├── hardware.*          Microcontrollers, readers, pins
│   │   └── language.*          Language setting
│   └── ui/                     One class per sidebar, tab and dialog
├── translations/               OmniSpool_de.ts (+ _en.ts for plurals)
├── tests/                      Qt Test programs (ctest), screenshots
├── docs/screenshots/           Rendered by tst_screenshots
├── docs/research/              Research notes for design decisions (with sources)
├── firmware/
│   ├── PROTOCOL.md             Serial JSON protocol (binding)
│   ├── README.md               Adding a reader platform
│   ├── libraries/OmniSpoolProtocol/  Shared protocol constants
│   └── esp8266/OmniSpool/      ESP8266 firmware
├── data/                       filament_db.json, bambu_dumps/, sources.json
└── tools/                      update_sources.py, parsers/
```

## Contributing

Contributions are welcome. Please read [CONTRIBUTING.md](CONTRIBUTING.md)
first; AI coding agents additionally follow [AGENTS.md](AGENTS.md).

## License

OmniSpool is licensed under the GNU Affero General Public License v3.0 or
later (AGPL-3.0-or-later), see [LICENSE](LICENSE). Third-party components and
data keep their own licenses, see
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
