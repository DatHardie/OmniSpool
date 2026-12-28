# Contributing to OmniSpool

Thank you for helping. These rules apply to everyone: people and AI coding
agents. Agents additionally follow [AGENTS.md](AGENTS.md).

Larger changes (new features, new dependencies, protocol changes, rewrites)
start with an issue, so the direction is agreed before work begins.

## 1. Responsibility

- You submit only what you understand and have checked yourself. "The AI
  wrote it" does not move the responsibility.
- One topic per pull request. No unrelated reformatting, renaming or
  refactoring on the side.

## 2. Evidence instead of assumptions

- Back technical statements with a source: data sheet and section, spec
  URL, commit, log line or your own measurement.
- Report only measured numbers as measurements. Do not present estimates or
  derived values as results.
- Anything you could not test is marked **not tested**, in the pull
  request and, where it matters for users, in the documentation.

## 3. Dependencies

Before you add or update a dependency (library, tool, data source, runtime,
GitHub Action), check and write down in the pull request:

- that it exists under exactly that name at its official source (AI tools
  invent package names),
- the version compared with the newest upstream version,
- maintenance: last release, open security issues, deprecation or freeze,
- end of support of what it needs (Qt, Python, compilers, base images),
- origin and checksum of downloaded files,
- a license compatible with AGPL-3.0-or-later.

Optional dependencies stay optional (see QtKeychain and libsodium in
`CMakeLists.txt`). Every new component goes into
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

## 4. Code

- **Change as little as possible** and reuse what exists.
- **Comments** are English and at most 8 words (`tst_comments`
  counts them). Explain why, not what.
- **Qt conventions**: [Qt Coding Style](https://wiki.qt.io/Qt_Coding_Style)
  and [Coding Conventions](https://wiki.qt.io/Coding_Conventions). In this
  project:
  - all user-visible texts in English inside `tr()` (free functions:
    `QCoreApplication::translate()`), `QT_NO_CAST_FROM_ASCII` stays on,
    string literals as `u"..."_s` / `"..."_L1`;
  - `src/core/` contains no widgets (`omnispool_core` links no Qt Widgets);
    one class per tab, panel or dialog in `src/ui/`;
  - asynchronous callbacks guard their objects (`QPointer`).
- **Every rule once**: what more than one of app, `omnispool-cli` and
  display needs goes into `OmniSpoolCore`; never copy a rule, table or
  message into another layer, move it
  ([layers](docs/development.md#layers)).
- **Qt-free core**: `firmware/libraries/OmniSpoolCore/` uses only C++17,
  the standard library and the protocol names (through `OscProtocol.h`):
  no Qt, no Arduino headers, no RTTI (built with
  `-fno-rtti` as on the device). Bytes are `osc::Bytes`; user-visible texts
  are `OSC_TR("context", "text")` so that `update_translations` finds them,
  without plural forms (`%n`) or disambiguation comments, which the device
  text table cannot hold.
  The app converts with `src/core/corebridge.h`.
- **Protocol**: all command, status and key names come from
  `firmware/libraries/OmniSpoolProtocol/src/OmniSpoolProtocol.h`. Change
  [firmware/PROTOCOL.md](firmware/PROTOCOL.md) and the header first, the rest in
  [this order](firmware/PROTOCOL.md#adding-new-commands). **From the first release on, protocol changes must
  stay compatible in both directions** (older app with newer firmware and the
  other way round); the rule is in
  [PROTOCOL.md](firmware/PROTOCOL.md#compatibility-rule). Commands that write
  to a tag require its `uid`. Increase
  `FW_VERSION` for every firmware behavior change and `SP_PROTOCOL_VERSION`
  when commands, keys or status values are added. Firmware messages are
  English.
- **Firmware images**: after raising `FW_VERSION`, renew `firmware/images`
  ([commands](docs/development.md#after-a-change)) and
  commit them with the source; `tst_firmwareflasher` compares the versions.
  Before the first release, images may be renewed without a new number while
  no release and no device in use has that number: devices are offered an
  update only for a higher one.
  A board image with its own count (`FW_VERSION_<ID>`, above `FW_VERSION`)
  raises only that count when only its board block, `OmniSpoolDevice` or
  `OmniSpoolCore` changes what the board does (only display boards contain
  them, except what `OmniSpoolUpdate` uses), and `update_firmware_image_<id>`
  renews just that image. A change of the sketch, the reader drivers,
  `OmniSpoolUpdate` or what it uses of `OmniSpoolCore` (`OscRelease`,
  `OscOnline`, `OscAccess`) raises both; a protocol change renews all images.
  Without these cores, say so in the pull request. A new core needs its license
  texts in `firmware/images/licenses` and
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md#reader-firmware-images);
  if its license does not allow the image, exclude the board in
  `cmake/firmware.cmake`.
- **Tag formats** of other projects (OpenSpool, Bambu Lab, OpenPrintTag, TigerTag) are
  written exactly as specified, so that every known reader still works.
  Extensions are optional fields only. Reading stays tolerant (e.g.
  `color_hex` with `#` or 8 digits, numbers instead of strings).
- **Generated files** are never edited by hand: `data/` (except the source
  list `data/sources.json`), `firmware/images/OmniSpool-*`,
  `docs/screenshots/`, and `src/i18n/OsdTextsDe.cpp` and `src/data/Osd*Data.cpp`
  of `OmniSpoolDevice`. What makes them:
  [after a change](docs/development.md#after-a-change),
  [data](docs/development.md#filament-data-and-bambu-dumps).

## 5. Tests

- Every change comes with tests that use **valid and invalid** values.
- Run the test programs from the same build folder under the same names:
  `ctest --test-dir build --output-on-failure -j 8`.
- Before a release, `tests/release_tests.py` runs them from a fresh clone, and the tests with real readers, tags and
  servers ([Development](docs/development.md#before-a-release)).
- Never weaken, skip or delete a test to make a change pass.
- Tests never touch the real system keychain or a real reader. Hardware
  tests (`OMNISPOOL_TEST_PORT`) and keychain tests (`OMNISPOOL_TEST_KEYCHAIN`)
  run only on purpose, also under `ctest` when these variables are set; see
  [Development](docs/development.md#tests).

## 6. User interface and documentation

After a change that users can see:

- update the translations, the tables of the device screens and the screenshots
  ([commands](docs/development.md#after-a-change)) and commit them; in German an
  NFC tag is "das Tag";
- update the documentation, each fact in one place only:

  - What OmniSpool can do, a new source or project we use: [README.md](README.md), under 1000 words. What an Arduino
    core, LVGL or a flashing tool contains goes only into [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
  - How a tab or tool works: [docs/user-guide.md](docs/user-guide.md).
  - Tags, boards, reader modules, wiring: [docs/supported-tags.md](docs/supported-tags.md),
    [docs/hardware/](docs/hardware/README.md).
  - A test on real hardware: [docs/test-status.md](docs/test-status.md).
  - Build options, folders, layers, tests: [docs/building.md](docs/building.md),
    [docs/development.md](docs/development.md).
  - Command line, protocol: [docs/CLI.md](docs/CLI.md), [firmware/PROTOCOL.md](firmware/PROTOCOL.md).
  - Anything users notice: one line in [CHANGELOG.md](CHANGELOG.md). Finished items leave [ROADMAP.md](ROADMAP.md).

  User pages say what to do and what to watch out for, not how it works inside: no test logs, no
  history, no data sheet references.

Required for every mode that writes tags, now and in the future:

- Check before writing. Add a function in `OmniSpoolCore`
  (`osc::writecheck::<mode>()` in `OscWriteCheck.cpp`, or the `check()` of the
  flow, as the tag clone and the sector scan have) that returns the
  reasons why the mode cannot write the analysed tag (empty if it can). Start
  every write through `WriteGate::start()`, on a display as an `osd::Mode`
  with `writes()`. Both run the read-only tag analysis, let `osc::gate`
  decide, and either refuse without sending a write command (reason,
  analysis line, reset hint) or call the write flow. A missing password or
  other input is no reason to refuse; the write flow asks for it. Tag clone
  and reset ask for none: they try the saved ones and refuse a tag whose
  password OmniSpool does not know, as a display does, where none can be
  typed. TigerTag refuses every tag with a password.
- When writing still fails (write error) and a reset can help, as for OpenSpool and
  the Bambu Lab clone, the flow gives a short reason and
  sets `FlowNext::Hint::Reset`. Not for "no tag". `src/core` reports hints as
  `Hint`; tabs turn them into log links with `ui::linkFor()`, the command
  line prints them.
- Commands, options, JSON keys, codes and question IDs of `omnispool-cli`
  change only compatibly ([docs/CLI.md](docs/CLI.md#compatibility-rule));
  add every new one to `tst_cli`.
- Ask before risky steps with an `osc::Question` of the flow
  (`FlowNext::Kind::Ask`) and a stable question ID (e.g. `magic-cuid`), not
  with a `QMessageBox`. On the PC an `Asker` (`src/core/frontend.h`) shows
  it, in the app `DialogAsker`; a display shows it itself. Flashing firmware is the exception: the app shows
  the question of `FirmwareUpdate` in boxes of its own.
- Report steps of long processes to `ReaderConnection::processes()` so the
  status bar shows them.
- Bind every button that sends reader commands with `ui::needsReader()`:
  it is enabled only while a reader is connected and idle.

Forms with filament fields (brand, filament type, material, color, color
code) use `FilamentChecks` (`src/ui/filamentchecks.h`) for the checks
between these fields and `filamentcolors` for own colors. The color lookup is
in `filamentcheck`, which also gives the hints of the command line. A dialog
that a focus change can trigger goes through `ui::whenInputFree()`; opened during
a mouse press, it would leave the clicked button pressed.

Design decisions about tag formats, readers and controllers are based on the
research notes in [docs/research/](docs/research/). Check them before such a
decision and update them (with sources and date) when you learn something
new.

## 7. Platforms

OmniSpool is written for Windows, Linux and macOS, including ARM
([what is tested](docs/test-status.md#computers)). Platform-specific
code needs an equivalent or a clean fallback on the other platforms. Say in
the pull request on which platforms you built and tested; the rest is
**not tested**.

## 8. Commits and pull requests

- Short, factual commit messages and pull request texts: what and why.
- **AI assistance is disclosed** with one trailer per tool in the commit
  message, and a sentence in the pull request:

  ```
  Assisted-by: <tool>:<model>
  ```

  If the tool has a commit address that GitHub links to an account, it is
  added as co-author too, so GitHub shows it on the commit (Claude:
  `Co-authored-by: Claude <noreply@anthropic.com>`):

  ```
  Co-authored-by: <tool> <address>
  ```

  The person submitting stays the author and is responsible. AI tools never
  sign off and are never the commit author, only co-author.
- No secrets or personal data in code, tests, logs, screenshots or commits
  (passwords, keys, tokens, keychain contents, personal paths or names).

## 9. Specifications

These are binding for the formats OmniSpool reads and writes:

**Reader and Spoolman**

- Reader protocol: [firmware/PROTOCOL.md](firmware/PROTOCOL.md)
- Spoolman API: [Spoolman](https://github.com/Donkie/Spoolman) REST API v1 (`spoolman/api/v1/`); native tags from
  0.27.0

**Filament formats**

- OpenSpool: [spuder/OpenSpool](https://github.com/spuder/OpenSpool), [openspool.io](https://openspool.io). Known
  readers: OpenSpool firmware,
  [Snapmaker U1 extended firmware](https://github.com/paxx12-snapmaker-u1/SnapmakerU1-Extended-Firmware).
- OpenPrintTag: [openprinttag.org](https://openprinttag.org),
  [specs.openprinttag.org](https://specs.openprinttag.org)
- TigerTag: [TigerTag-RFID-Guide](https://github.com/TigerTag-Project/TigerTag-RFID-Guide), README and `database/`
- Bambu Lab: [Bambu Research Group RFID Tag Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide). Magic
  cards and the AMS:
  [docs/WriteTags.md](https://github.com/queengooborg/Bambu-Lab-RFID-Tag-Guide/blob/main/docs/WriteTags.md) in
  queengooborg's fork.

**Tags**

- Tag identification (ATQA, SAK, GET_VERSION): NXP AN10833 "MIFARE type identification procedure"
- NDEF, Type 2 Tag: NFC Forum NDEF and Type 2 Tag specifications
- NTAG213/215/216: NXP data sheet "NTAG213/215/216", Rev. 3.2
- MIFARE Classic: NXP data sheets MF1S50YYX_V1 (1K) and MF1S70YYX_V1 (4K), Rev. 3.2; access conditions in §8.7
- NDEF on MIFARE Classic: NXP AN1304 "NFC Type MIFARE Classic Tag Operation" and NXP AN10787 "MIFARE Application
  Directory (MAD)"
- Magic cards: Proxmark3
  [`doc/magic_cards_notes.md`](https://github.com/RfidResearchGroup/proxmark3/blob/master/doc/magic_cards_notes.md)
  and `armsrc/mifarecmd.c` (facts only, see §11)
- NFC-V tags (ISO/IEC 15693-3): ST data sheet DS13519 (ST25DVxxKC), Rev. 9
- ICODE SLIX2: NXP data sheet SL2S2602, Rev. 4.2

## 10. Contributing to the projects we use

Fixes and data that belong to another project go there, following that
project's rules. Before working on anything that comes from or goes to
another project, read its current rules (`CONTRIBUTING.md`, `AGENTS.md`,
templates, wiki); for forks, those of the original repository. The list is
a summary, not a replacement:

**Filament data and tag formats**

- [SpoolmanDB](https://github.com/Donkie/SpoolmanDB):
  [CONTRIBUTING.md](https://github.com/Donkie/SpoolmanDB/blob/main/CONTRIBUTING.md) (as of 2026-12-03)
  - One manufacturer per PR, sources for every value.
  - **No AI-generated data**, `spool_weight` only if measured.
- [Bambu-Lab-RFID-Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library): README, section "Contributing"
  (as of 2026-12-03)
  - Real tag dumps in the documented folder structure.
- [OpenSpool](https://github.com/spuder/OpenSpool): no contribution guide (as of 2026-12-03)
  - Open an issue first.
- [OpenPrintTag](https://github.com/prusa3d/OpenPrintTag):
  [Contributing](https://github.com/prusa3d/OpenPrintTag/blob/main/docs_src/contributing.md) (as of 2026-12-18)
  - Specification changes by pull request, arbitration solely by Prusa.
  - Reviews by the original author (`CODEOWNERS`).
  - Pre-commit hooks: trailing whitespace, end of file, LF line endings, YAML check, large files, ruff format.
- [OpenPrintTag Material Database](https://github.com/OpenPrintTag/openprinttag-database):
  [CONTRIBUTING.md](https://github.com/OpenPrintTag/openprinttag-database/blob/main/CONTRIBUTING.md) (as of 2026-12-28)
  - One YAML file per brand, material and package; `make validate` must pass.
  - Slugs in lower case with hyphens; UUID fields stay empty, the validation fills them.
- [TigerTag-RFID-Guide](https://github.com/TigerTag-Project/TigerTag-RFID-Guide):
  [CONTRIBUTING.md](https://github.com/TigerTag-Project/TigerTag-RFID-Guide/blob/main/CONTRIBUTING.md)
  (as of 2026-12-24)
  - Corrections by pull request, changes of the format only by an issue (TEP).
  - No pull requests for `database/` (generated).
  - Its `AGENTS.md` wants no mention of AI in commits and pull requests there.
- [RFID Tag Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide): no license, no contribution guide
  (as of 2026-12-11)
  - README, section "How to contribute": tag data via Discord.
  - Use only its documented facts (§11).

**Arduino cores and SDK**

- [ESP8266 Arduino core](https://github.com/esp8266/Arduino): README, section "Contributing" (as of 2026-12-03)
  - Discuss larger changes in an issue first.
  - One topic per PR, squash fix-up commits.
- [Arduino core for ESP32](https://github.com/espressif/arduino-esp32):
  [Contributions Guide](https://github.com/espressif/arduino-esp32/blob/master/docs/en/contributing.rst)
  (as of 2026-12-11)
  - English only, own work or LGPL-2.1-compatible license.
  - One major change per PR, fix-up commits squashed.
- [arduino-pico](https://github.com/earlephilhower/arduino-pico):
  [Contributing Guide](https://github.com/earlephilhower/arduino-pico/blob/master/docs/contrib.rst)
  (as of 2026-12-11)
  - One change per PR, 4-space indent formatted with `tests/restyle.sh`.
  - `boards.txt` is generated by `tools/makeboards.py`, never edited by hand.
- [Raspberry Pi Pico SDK](https://github.com/raspberrypi/pico-sdk):
  [CONTRIBUTING.md](https://github.com/raspberrypi/pico-sdk/blob/master/CONTRIBUTING.md) (as of 2026-12-11)
  - Pull requests against `develop`, not `master`.
  - BSD-3 license for contributions.

**Programs and libraries**

- [Spoolman](https://github.com/Donkie/Spoolman) (as of 2026-12-03)
  - Translations via Weblate, filament data via SpoolmanDB.
- [Qt](https://www.qt.io/): [Qt Contribution Guidelines](https://wiki.qt.io/Qt_Contribution_Guidelines)
  (as of 2026-12-03)
  - Gerrit, not GitHub.
- [ndeflib](https://github.com/nfcpy/ndeflib):
  [CONTRIBUTING.rst](https://github.com/nfcpy/ndeflib/blob/master/CONTRIBUTING.rst) (as of 2026-12-18)
  - Tests with every patch, PEP 8 and PEP 257. Last change 2020.
- [PyYAML](https://github.com/yaml/pyyaml): README (as of 2026-12-18)
  - Bug reports and feature requests in its issue tracker.

Projects without written rules (QtKeychain, libsodium; M5Unit-NFC 0.2.0
and M5Utility 0.3.1 ship none): issue first, small focused pull requests.

## 11. Licenses

- Your contribution is licensed under AGPL-3.0-or-later, like OmniSpool.
- Copy code only from sources with a compatible license, keep their
  copyright notice and record them in
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). From sources without a
  license (e.g. the RFID Tag Guide), and from Proxmark3 (§9), use only
  documented facts, never code.
- Shipped data keeps its license, listed in
  [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- "TigerTag" is a trademark: write "compatible with TigerTag", use no logo, and call a tag certified only if its
  signature is valid ([TRADEMARK.md](https://github.com/TigerTag-Project/TigerTag-RFID-Guide/blob/main/TRADEMARK.md)).
- Qt is linked dynamically under LGPL-3.0; binary releases ship the license
  text and allow replacing the Qt libraries.
- AI-generated code must not reproduce third-party code. If you cannot rule
  that out, do not submit it.
