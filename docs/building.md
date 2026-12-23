# Building

You need CMake 3.16 or newer, a C++ compiler and Qt 6.7 or newer (Core, Gui, Widgets,
Network, SerialPort, LinguistTools, Test).

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt install path>
cmake --build build
ctest --test-dir build --output-on-failure
```

With Python 3 found, `ctest` also runs `tst_sources`, which needs PyYAML (`pip install pyyaml`,
Arch `python-yaml`, Debian/Ubuntu `python3-yaml`).

On Windows the MinGW compiler that comes with Qt is enough; put CMake and the compiler in
`PATH`. The programs `OmniSpool` and `omnispool-cli` are in the build folder and start
without Qt in `PATH`.

CMake downloads everything else and checks it (SHA-256): the flashing tools esptool,
avrdude, dfu-util and bossac, and two optional libraries if they are not installed. If a
download fails, it builds without that part and says so. Where no flashing tool exists for your
platform (e.g. avrdude on macOS ARM), OmniSpool uses the one in `PATH`.

| Optional library | Without it |
|---------|------------|
| [QtKeychain](https://github.com/frankosterfeld/qtkeychain) | passwords are kept only until OmniSpool closes |
| [libsodium](https://libsodium.org) 1.0.13 or newer | passwords cannot be exported or imported |

Packages: Arch `qtkeychain-qt6 libsodium`, Debian/Ubuntu
`qtkeychain-qt6-dev libsodium-dev`, Homebrew `qtkeychain libsodium`. To build QtKeychain
itself, Linux needs Qt D-Bus and libsecret. With MSVC, install libsodium yourself.

## Options

| Option | Default | What it does |
|--------|---------|--------------|
| `OMNISPOOL_WITH_KEYCHAIN`, `OMNISPOOL_WITH_SODIUM` | `ON` | `OFF` builds without QtKeychain or libsodium |
| `OMNISPOOL_FETCH_LIBRARIES` | `ON` | `OFF` uses only installed QtKeychain and libsodium |
| `OMNISPOOL_FETCH_ESPTOOL`, `OMNISPOOL_FETCH_ARDUINO_TOOLS` | `ON` | `OFF` downloads no flashing tools; OmniSpool then uses `esptool` (version 5 or newer), `avrdude`, `dfu-util` and `bossac` from `PATH` |
| `OMNISPOOL_BUILD_FIRMWARE` | `OFF` | `ON` builds the reader firmware instead of using the shipped images; for the LCDWIKI ES3C40P it downloads [LVGL](https://github.com/lvgl/lvgl) 9.6.1 and the font [Noto Sans](https://github.com/notofonts/latin-greek-cyrillic) 2.015 (SHA-256 checked) |

## Reader firmware

### Boards without a shipped image

`firmware/images` holds the firmware for 34 of the 48 boards. For the **Arduino Uno R4** and
all boards with an **STM32** chip the licenses do not allow that
([details](../THIRD_PARTY_NOTICES.md#reader-firmware-images)). To build it yourself:

1. Install [arduino-cli](https://arduino.github.io/arduino-cli/) and the Arduino core of your
   board: `arduino:renesas_uno` or `STMicroelectronics:stm32`
   ([package index](https://github.com/stm32duino/Arduino_Core_STM32#getting-started)).
2. Build OmniSpool with `-DOMNISPOOL_BUILD_FIRMWARE=ON`. **Flash firmware** then finds the
   image. Boards whose core is not installed keep the shipped one.

### Build the firmware with arduino-cli

Without the app, e.g. for a NodeMCU:

```bash
arduino-cli core install esp8266:esp8266 --additional-urls https://arduino.esp8266.com/stable/package_esp8266com_index.json
arduino-cli compile --fqbn esp8266:esp8266:d1_mini --libraries firmware/libraries --upload -p /dev/ttyUSB0 firmware/OmniSpool
```

| Board | Package index for `--additional-urls` | `--fqbn` |
|---|---|---|
| ESP32-S3, **not** the LCDWIKI ES3C40P (only with `-DOMNISPOOL_BUILD_FIRMWARE=ON`) | `https://espressif.github.io/arduino-esp32/package_esp32_index.json` | `esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default,PartitionScheme=min_spiffs` |
| Raspberry Pi Pico | `https://github.com/earlephilhower/arduino-pico/releases/download/global/package_rp2040_index.json` | `rp2040:rp2040:rpipico`, Pico 2: `rp2040:rp2040:rpipico2` |
| all others | | [cmake/firmware.cmake](../cmake/firmware.cmake) |

On Windows the port is a COM port, e.g. `-p COM3`. For a Pico, use `--output-dir build-pico`
instead of `--upload` and copy the `.uf2` file to its drive. In the Arduino IDE, copy
`OmniSpoolProtocol`, `OmniSpoolReaders` and, for ESP boards, `OmniSpoolUpdate` and `OmniSpoolCore` from
`firmware/libraries` into your sketchbook's `libraries` folder first. The ESP32 core takes about 7 GB on disk.

### Updates over Wi-Fi

Boards with an ESP32 (except ESP32-H2) or ESP8266 can load a new firmware from the latest GitHub
release themselves. They only install files signed with the key whose public part is compiled in.
The repository holds no key yet, so the shipped firmware does not offer it.

1. Create the key once, with OpenSSL 3.0 or newer, and keep it and its passphrase outside the
   repository. Without it no device takes another update over Wi-Fi, only over USB:

   ```bash
   openssl genpkey -algorithm EC -pkeyopt ec_paramgen_curve:P-256 -aes256 -out ~/omnispool-update-key.pem
   python3 -I tools/make_device_update.py --public ~/omnispool-update-key.pem
   ```

2. Put the printed public key into `OMNISPOOL_UPDATE_KEY` in
   `firmware/libraries/OmniSpoolUpdate/src/OsuKey.h`, raise `FW_VERSION` and
   `FW_VERSION_ESP32S3_LCDWIKI_ES3C40P` if their present values are released already, and renew the
   images ([After a change](development.md#after-a-change)).
3. For every release, sign the images from `firmware/images` and attach all files to the release:

   ```bash
   python3 -I tools/make_device_update.py --key ~/omnispool-update-key.pem --out release
   ```

To change the key, put the new public key into the firmware, but sign this one release with the
old key and `--new-public` with the new public key.

## Platforms

| Platform | State |
|---|---|
| Linux x86_64 | built and tested, our main platform |
| Windows 11 x86_64, MinGW | built, all automated tests passed on 2026-12-16, not tested since; with a reader only partly tested ([test status](test-status.md)) |
| Windows with MSVC, macOS, ARM | not tested |
