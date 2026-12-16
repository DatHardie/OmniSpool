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
- send write commands to a real reader (`ntagwrite`, `ntagprotect`,
  `ntagunprotect`, `ntaglock`, `mfcwrite`, `scan` (writes blocks back),
  `raw`, or `omnispool-cli openspool write`, `openspool unprotect`,
  `tag reset`, `tag clone`, `classic scan`, `bambu clone`,
  `reader send`, `firmware flash`), run
  `tst_hardware` or flash firmware. `ntaglock`, the MIFARE Classic
  read-only protection and sealing a UFUID card are **permanent**; a failed
  Bambu clone can ruin a magic card;
- install software, change system settings or use root rights;
- add a dependency.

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
- From the first release on, our own reader protocol changes only
  compatibly in both directions
  ([PROTOCOL.md](firmware/PROTOCOL.md#compatibility-rule)): never remove,
  rename or redefine a command, key, status value, error code or event
  name. Before it, an incompatible change needs the human's OK.

## Verify, do not guess

- Build and run the tests before you report a result, and report the real
  output. Write "not tested" for everything you did not run.
- Check every API, CMake command, package and protocol name against its
  source: the Qt documentation for the Qt version in `CMakeLists.txt`, the
  headers, `OmniSpoolProtocol.h`. Do not invent names, fields or versions.
- Give sources for technical claims (file:line, data sheet section, URL).
- When the request is unclear, ask. Collect the questions for larger changes
  before you start.

## Stay in scope

- Make the smallest change that solves the task. No drive-by reformatting,
  renaming, refactoring or "cleanup".
- Never weaken, skip or delete tests to get a green run.
- Do not edit generated files by hand (`data/`); regenerate them with
  `tools/update_sources.py`.
- Keep README, ROADMAP, PROTOCOL, translations and screenshots in sync with
  the change (CONTRIBUTING.md §6).
- Every mode that writes tags checks the tag through `WriteGate` and a
  `writecheck::<mode>()` function before it writes and refuses without a
  write attempt (CONTRIBUTING.md §6). This is a hard requirement for new
  modes.

## Data, secrets, licenses

- Never generate filament data (temperatures, weights, colors, densities).
  Take it from a cited source or leave it empty. SpoolmanDB rejects
  AI-generated data.
- Never put passwords, keys, keychain contents, tokens, personal names or
  local paths into code, tests, logs, screenshots or commits.
- Do not paste code from other projects unless its license is compatible and
  it is recorded in THIRD_PARTY_NOTICES.md.

## Commands

```bash
cmake -B build -DCMAKE_PREFIX_PATH=<Qt install path>   # configure
cmake --build build                                    # build
ctest --test-dir build --output-on-failure             # all tests
cmake --build build --target update_translations       # after text changes
cmake --build build --target update_screenshots        # after UI changes
cmake --build build --target update_firmware_images    # after FW_VERSION changes
build/omnispool-cli --port /dev/ttyUSB0 --json tag info # CLI, docs/CLI.md
arduino-cli compile --fqbn esp8266:esp8266:d1_mini --libraries firmware/libraries firmware/OmniSpool
arduino-cli compile --fqbn esp32:esp32:esp32s3:USBMode=hwcdc,CDCOnBoot=default --libraries firmware/libraries firmware/OmniSpool
arduino-cli compile --fqbn rp2040:rp2040:rpipico --libraries firmware/libraries firmware/OmniSpool
```

Tests run with `QT_QPA_PLATFORM=offscreen`, `OMNISPOOL_NO_KEYCHAIN=1` and
`OMNISPOOL_BAMBU_SCANS_DIR` (set by ctest).
