# Building

You need CMake 3.16 or newer, a C++ compiler and Qt 6.7 or newer (Core, Gui, Widgets,
Network, SerialPort, LinguistTools, Test). Newer Qt versions need a newer CMake (Qt 6.12: 3.25). The `ctest`
command below needs CMake 3.20, the tests on Windows 3.22 (the `update_*` targets
3.25); `-DBUILD_TESTING=OFF` builds without them.

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt install path>
cmake --build build
ctest --test-dir build --output-on-failure -j 8
```

With Python 3.12 or newer, `ctest` also runs `tst_comments`, `tst_release` and `tst_sources`; a part of the last one
needs PyYAML (`pip install pyyaml`, Arch `python-yaml`, Debian/Ubuntu `python3-yaml`). Without it CMake warns and that
part is skipped; run the first command again after installing it.

On Windows the MinGW compiler that comes with Qt is enough; put CMake and the compiler in
`PATH`. The programs `OmniSpool` and `omnispool-cli` are in the build folder and start
without Qt in `PATH`.

CMake downloads everything else and checks it (SHA-256): the flashing tools esptool,
avrdude, dfu-util and bossac, and two optional libraries if they are not installed. If a
download fails, it builds without that part and says so. Where no flashing tool exists for your
platform (e.g. avrdude on macOS ARM), OmniSpool uses the one in `PATH` or from Homebrew (`brew install avrdude`).

The first build also loads the [databases](development.md#filament-data-and-bambu-dumps) from their projects and checks
every file. Without internet it warns: OmniSpool then has no brands, products and dumps, the tests that need them are
skipped, and the next build tries again.

The optional libraries:

- [QtKeychain](https://github.com/frankosterfeld/qtkeychain): without it, passwords are kept only until OmniSpool
  closes.
- [libsodium](https://libsodium.org) 1.0.13 or newer: without it, passwords cannot be exported or imported, and
  `tst_deviceport` and `tst_devicescript` do not run.

Packages: Arch `qtkeychain-qt6 libsodium`, Debian/Ubuntu
`qtkeychain-qt6-dev libsodium-dev`, Homebrew `qtkeychain libsodium`. To build QtKeychain
itself, Linux needs Qt D-Bus and libsecret. With MSVC, install libsodium yourself.

## Options

- `OMNISPOOL_WITH_KEYCHAIN`, `OMNISPOOL_WITH_SODIUM` (default `ON`): `OFF` builds without QtKeychain or libsodium.
- `OMNISPOOL_FETCH_LIBRARIES` (default `ON`): `OFF` uses only installed QtKeychain and libsodium. It also leaves out
  `tst_deviceui`, `tst_deviceport` and `tst_devicescript`: for them the build downloads
  [LVGL](https://github.com/lvgl/lvgl) 9.6.1 and the font
  [Noto Sans](https://github.com/notofonts/latin-greek-cyrillic) 2.015 (SHA-256 checked).
- `OMNISPOOL_FETCH_ESPTOOL`, `OMNISPOOL_FETCH_ARDUINO_TOOLS` (default `ON`): `OFF` downloads no flashing tools.
  OmniSpool then uses `esptool` (version 5 or newer), `avrdude`, `dfu-util` and `bossac` from `PATH`.
- `OMNISPOOL_BUILD_FIRMWARE` (default `OFF`): `ON` builds the reader firmware instead of using the shipped images. The
  LCDWIKI ES3C40P needs LVGL and Noto Sans, too.
- `OMNISPOOL_FETCH_DATA` (default `ON`): `OFF` loads no databases; those in `build/data/originals` stay in use. When
  cross compiling, copy that folder from a native build.
- `OMNISPOOL_PACKAGE` (default `OFF`): `ON` makes a [package](#packages).

## Install

`cmake --install build --prefix <folder>` installs OmniSpool for this computer; it uses the installed Qt. Tested on Linux
only.

## Packages

A package also runs where no Qt is installed. It needs the Qt from qt.io, with the Qt of a distribution
`package_tests.py` fails at `libraries`:

```bash
cmake -B build/package -DCMAKE_BUILD_TYPE=Release -DOMNISPOOL_PACKAGE=ON -DBUILD_TESTING=OFF -DCMAKE_PREFIX_PATH=<Qt install path>
cmake --build build/package
(cd build/package && cpack)
python3 tests/package_tests.py build/package/OmniSpool-*.tar.gz
```

- Linux: `.tar.gz`; `packaging/appimage.sh` makes an AppImage from it. QtKeychain is built in and needs Qt D-Bus
  and the headers of libsecret. The package runs on systems with the same or a newer glibc than the computer that
  built it.
- Windows: `.zip` and an installer, needs CMake 3.27 and [Inno Setup](https://jrsoftware.org/isinfo.php) 6.3.
- macOS: `.dmg` for the processor of the computer that built it.
- The packages are not signed: Windows and macOS warn at the first start.
- A download that fails is an error here, not a warning.

[packages.yml](../.github/workflows/packages.yml) builds, tests and checks the packages for all systems on GitHub,
after a push to the branch `packages`. They are kept there for five days.

## Reader firmware

### Boards without a shipped image

`firmware/images` holds the firmware for 23 of the 25 boards. For the **Arduino Uno R4**
(Minima and WiFi) the licenses do not allow that
([details](../THIRD_PARTY_NOTICES.md#reader-firmware-images)). To build it yourself:

1. Install [arduino-cli](https://arduino.github.io/arduino-cli/) and the Arduino core
   `arduino:renesas_uno`.
2. Build OmniSpool with `-DOMNISPOOL_BUILD_FIRMWARE=ON`. **Flash firmware** then finds the
   image. Boards whose core is not installed keep the shipped one.

### Build the firmware with arduino-cli

Without the app, e.g. for a NodeMCU:

```bash
arduino-cli core install esp8266:esp8266@3.1.2 --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli compile --fqbn esp8266:esp8266:d1_mini --libraries firmware/libraries --upload -p /dev/ttyUSB0 firmware/OmniSpool
```

For another board, change the core, the package index (`--additional-urls`) and `--fqbn`:

- **ESP32-S3**, **not** the LCDWIKI ES3C40P (only with `-DOMNISPOOL_BUILD_FIRMWARE=ON`)
  - Core: `esp32:esp32@4.0.0`
  - Package index: `https://espressif.github.io/arduino-esp32/package_esp32_index.json`
  - `--fqbn`: `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=min_spiffs`
- **Raspberry Pi Pico**
  - Core: `rp2040:rp2040@6.5.0`
  - Package index:
    `https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json`
  - `--fqbn`: `rp2040:rp2040:rpipico`, Pico 2: `rp2040:rp2040:rpipico2`
- **All others**: see [cmake/firmware.cmake](../cmake/firmware.cmake), the core in `_fw_core_versions`, `--fqbn` in
  `_fw_targets`.

The shipped images are built with these versions of the cores. `+NAME` at the end of an entry in `_fw_targets` is not part
of the FQBN: pass `--build-property compiler.cpp.extra_flags=-DNAME` instead. Without it a toolhead board gets the
firmware of the Pico, with other pins and without the line that keeps its heater off.

On Windows the port is a COM port, e.g. `-p COM3`. For a Pico, use `--output-dir build-pico`
instead of `--upload` and copy the `.uf2` file to its drive. In the Arduino IDE, copy
`OmniSpoolProtocol`, `OmniSpoolReaders` and, for ESP boards, `OmniSpoolUpdate` and `OmniSpoolCore` from
`firmware/libraries` into your sketchbook's `libraries` folder first, and for ESP32 boards choose *Tools → Partition
Scheme → Minimal SPIFFS (1.9MB APP with OTA/128KB SPIFFS)*: with a smaller one the board cannot take updates by
itself later. The ESP32 core takes about 7 GB on disk.

### Updates over Wi-Fi

Your own build goes to any board from the app: **Flash firmware → Other file...**, to ESP boards also
[over Wi-Fi](getting-started.md#5-use-the-reader-over-wi-fi). The same from the command line:

```bash
build/omnispool-cli --port wifi:omnispool-1a2b3c firmware flash --file build-esp32/OmniSpool.ino.merged.bin
```

They can also load it from a web server:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32:PartitionScheme=min_spiffs --libraries firmware/libraries --output-dir build-esp32 firmware/OmniSpool
python3 -m http.server 8000 --directory build-esp32
build/omnispool-cli --port /dev/ttyUSB0 firmware flash --url http://192.168.1.5:8000/OmniSpool.ino.bin
```

ESP readers, asked by the app or `omnispool-cli`, and the LCDWIKI ES3C40P load `OmniSpool-<board>.bin` from the latest
GitHub release: attach the `.bin`
and `.json` files of `firmware/images` to a release. The `.json` tells the version and lets the board refuse a
file for another board and a damaged download.
