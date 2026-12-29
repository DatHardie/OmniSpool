# Instructions for AI coding agents

This file is for AI coding agents (Claude Code, Codex, Copilot, Cursor and
others) working on OmniSpool. **[CONTRIBUTING.md](CONTRIBUTING.md) applies in
full.** The rules below add what goes wrong most often when AI is involved.

## Ask a human first

Never do any of the following without an explicit OK from the human you work
for, given for that specific action:

- commit, push, merge, tag or create releases;
- open, comment on, label or close issues and pull requests, or post
  anywhere else;
- send write commands to a real reader: the firmware commands `ntagwrite`,
  `ntagprotect`, `ntagunprotect`, `ntaglock`, `mfcwrite`, `scan` (writes
  blocks back), `raw`, `fwupdate`, `fwload` (they replace the firmware), and `i15xfer` with any code but 20h, 23h, 2Bh, 2Ch,
  30h, 33h, 3Bh and 3Ch ([PROTOCOL.md](firmware/PROTOCOL.md#i15xfer)); or
  `omnispool-cli openspool write`, `openspool unprotect`,
  `openprinttag write`, `openprinttag unprotect`, `tigertag write`, `type5 write`,
  `tag reset`, `tag clone`, `classic scan`, `bambu clone`, `reader send`,
  `firmware flash`. Several of them ask no question first. Also: run
  `tst_hardware` or `tests/release_tests.py` with `--reader`, or flash firmware;
- answer a question of `omnispool-cli`, with `--confirm <id>` or a `y` at
  its prompt. Without a terminal it answers `declined` and names the
  missing `--confirm`: then ask the human, do not add it;
- change the reader setting (`cfgset`, `--reader-setting`, `--settings` of
  `tests/release_tests.py`): it drives the pins it names until the board
  restarts;
- change the human's data outside the repository: `omnispool-cli spoolman
  link`, `spoolman unlink` (their Spoolman server), `passwords add`,
  `passwords remove`, `passwords import` (system keychain), `passwords
  export` (writes every saved tag password, encrypted, to a file),
  `passwords send`, `spoolman send` and the firmware commands `pwdsave`,
  `spoolsave` (save tag passwords or the Spoolman server on a display board),
  `wifi join`, `wifi forget`, `wifi protect`, `wifi unprotect` and the
  firmware commands `wifiset`, `wifipwd` (Wi-Fi network and access password
  stored on a board),
  `bambu read` without `--no-save` (their scan collection), `database update` and `database send` (their product data),
  `--reader-password-stdin` (the access key goes into the system keychain), or run
  `tst_keychain` with `OMNISPOOL_TEST_KEYCHAIN=1` or
  `tests/release_tests.py` with `--keychain` or `--spoolman`;
- install software, change system settings or use root rights;
- add or update a dependency (library, tool, data source, runtime, GitHub
  Action), also with `tools/update_sources.py --bump`.

**Permanent**, among others: `ntaglock`, `ntagwrite` on page 3 (CC bits
are one-time programmable), the MIFARE Classic read-only protection,
`--protect lock` of `openspool write` and `openprinttag write`; through
`i15xfer` the lock commands 22h, 28h, 2Ah, 32h and the NXP commands A4h,
A6h, B5h, B7h, B9h (DESTROY) and BBh; the steps behind the questions
`lock-permanent`, `ntag-cc`, `magic-fuid`, `magic-ufuid`, `tigertag-signed` and `reset-unrecoverable`
([CLI.md](docs/CLI.md#questions)), such as writing a FUID card, sealing a
UFUID card or resetting a Bambu Lab tag whose block 0 cannot be written.
A failed Bambu clone can ruin a magic card; a wrong ICODE SLIX2 password
mutes the tag until the field goes off.

Never sign off (`Signed-off-by`) or set yourself as commit author. Suggest the
`Assisted-by: <tool>:<model>` trailer and, if your tool has a commit address
GitHub links to an account, a `Co-authored-by:` trailer to the human
(CONTRIBUTING.md §8).

## Rules of the origin repositories

OmniSpool builds on other projects (libraries, data, formats). Their rules
apply as well, not only ours:

- Before you change anything that comes from, belongs to or is sent to
  another project (code, data, a format, an issue, a pull request), read that
  project's rules and follow them: `CONTRIBUTING.md`, `AGENTS.md`, issue and
  pull request templates, contribution pages in its wiki or docs. For a fork,
  the rules of the original repository apply.
- Known rules are summarized in CONTRIBUTING.md §10. Check the original for
  updates before you rely on the summary.
- Formats and protocols defined by other projects (e.g. OpenSpool) are used
  exactly as specified. Write only what existing readers understand; extend
  them only in ways that keep every known reader working.
- From the first release on, the reader protocol and the `omnispool-cli`
  interface change only compatibly in both directions
  ([PROTOCOL.md](firmware/PROTOCOL.md#compatibility-rule),
  [CLI.md](docs/CLI.md#compatibility-rule)): never remove, rename or
  redefine a command, option, key, status value, code, exit code, question
  ID or event name, never make an optional key or option required, never
  change what a command does by default. Every addition raises
  `SP_PROTOCOL_VERSION` or the `cli` level; new CLI names go into
  `tst_cli`. Before the first release, an incompatible change needs the
  human's OK.

## Verify, do not guess

- Build and run the tests before you report a result, and report the real
  output. Write "not tested" for everything you did not run.
- Check every API, CMake command, package and protocol name against its
  source: the Qt documentation for the Qt version in `CMakeLists.txt`, the
  headers, `OmniSpoolProtocol.h`. Do not invent names, fields or versions.
- Give sources for technical claims (file:line, data sheet section, URL).
- When the request is unclear, ask. Collect the questions for larger changes
  before you start.

## Where logic belongs

Every rule exists once ([layers](docs/development.md#layers)):

- What more than one of app, `omnispool-cli` and display needs goes into
  `firmware/libraries/OmniSpoolCore` (`osc::`, no Qt, no Arduino): tag
  formats, limits, checks before writing, flows with their questions,
  password rules, Spoolman.
- What only app and `omnispool-cli` share goes there behind a feature of
  `OscFeatures.h` (`#if OSC_FEATURE_...` around declaration and definition),
  so the image of a display leaves it out.
- `src/core` wraps it for Qt, does input and output and holds what only the
  PC does. `src/ui`, `src/cli` and `OmniSpoolDevice` show, ask and pass on;
  they contain no such rules.
- Updates and the network link of ESP boards are in
  `firmware/libraries/OmniSpoolUpdate`.
- Search `OmniSpoolCore` and `src/core` before you write a rule, table or
  message. If a second place needs it, move it there; never copy it, not
  even "as in the app".

## Stay in scope

- Make the smallest change that solves the task. No drive-by reformatting,
  renaming, refactoring or "cleanup".
- Never weaken, skip or delete tests to get a green run.
- Do not edit generated files by hand: `data/openprinttag.json` comes from
  `tools/update_sources.py`,
  `firmware/images/OmniSpool-*` from `update_firmware_images` or
  `update_firmware_image_<id>` (the license
  texts in `firmware/images/licenses` are kept by hand, CONTRIBUTING.md
  §4), `docs/screenshots/` from `update_screenshots`
  and `update_device_screenshots`,
  `firmware/libraries/OmniSpoolDevice/src/i18n/OsdTextsDe.cpp` from
  `update_device_texts`, `OsdFilamentData.cpp`, `OsdOpenPrintTagData.cpp` and
  `OsdTigerTagData.cpp` in `src/data` there from `update_device_filaments`,
  `update_device_openprinttag` and `update_device_tigertag`.
- Keep documentation, translations and screenshots in sync with
  the change (CONTRIBUTING.md §6).
- Every mode that writes tags checks the tag with a function of
  `OmniSpoolCore` behind `osc::gate` (`osc::writecheck::<mode>()` or the
  `check()` of its flow) before it writes and
  refuses without a write attempt (CONTRIBUTING.md §6). This is a hard
  requirement for new modes.

## Data, secrets, licenses

- Never generate filament data (temperatures, weights, colors, densities).
  Take it from a cited source or leave it empty. SpoolmanDB rejects
  AI-generated data.
- Never put passwords, keys, keychain contents, tokens, personal names or
  local paths into code, tests, logs, screenshots or commits.
- Copy code only from sources with a compatible license; keep its copyright
  notice and record it in THIRD_PARTY_NOTICES.md. From sources without a
  license (RFID Tag Guide) and from Proxmark3 use only documented facts,
  never code (CONTRIBUTING.md §9, §11).

## Commands

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt install path>   # configure
cmake --build build                                    # build
ctest --test-dir build --output-on-failure -j 8        # all required tests
python3 tests/release_tests.py                         # before a release, docs/development.md
cmake --build build --target update_translations       # after text changes
cmake --build build --target update_screenshots        # after UI changes
cmake --build build --target update_device_screenshots # after changes of the device screens
cmake --build build --target update_device_texts       # after translating texts of OmniSpoolCore or device screens, or putting them behind a feature
cmake --build build --target update_device_filaments   # after a new commit of spoolmandb in data/sources.json
cmake --build build --target update_device_openprinttag # after data/openprinttag.json changes
cmake --build build --target update_device_tigertag    # after a new commit of tigertag in data/sources.json
cmake --build build --target update_firmware_images    # after FW_VERSION changes; needs -DOMNISPOOL_BUILD_FIRMWARE=ON and the cores of all shipped images
cmake --build build --target update_firmware_image_<id> # after FW_VERSION_<ID> changes of a board image; needs -DOMNISPOOL_BUILD_FIRMWARE=ON and that board's core
build/omnispool-cli --port /dev/ttyUSB0 --json tag info # CLI, docs/CLI.md
arduino-cli compile --fqbn esp8266:esp8266:d1_mini --libraries firmware/libraries firmware/OmniSpool # other boards: docs/building.md
```

Tests run with `QT_QPA_PLATFORM=offscreen`, `OMNISPOOL_NO_KEYCHAIN=1`,
`OMNISPOOL_BAMBU_SCANS_DIR` and `OMNISPOOL_ORIGINALS_DIR` (set by ctest). ctest passes on
`OMNISPOOL_TEST_PORT` and `OMNISPOOL_TEST_KEYCHAIN` from your shell: then
`tst_hardware` writes to the real tag and `tst_keychain` uses the real
keychain. Never set them without the human's OK, nor
`OMNISPOOL_TEST_SETTINGS`.
