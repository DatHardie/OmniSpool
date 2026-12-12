# OmniSpool command line

`omnispool-cli` runs OmniSpool's flows without the window, for scripts,
other front ends and tests. It uses the same core as the app and the same
settings, data and translations.

Interface level 1: read-only commands. Write commands follow
([ROADMAP](../ROADMAP.md)). Tested on Linux x86_64 with the NodeMCU reader,
firmware 19 and one Gen 2/CUID card (2026-12-12): every command, including
errors (no Bambu tag, no NTAG, wrong port); NTAG tags only simulated.
Windows and macOS **not tested**.

## Usage

```bash
omnispool-cli [options] <command>
omnispool-cli --port /dev/ttyUSB0 --json openspool read
```

| Option | Meaning |
|--------|---------|
| `-p`, `--port <name>` | Serial port of the reader, e.g. `/dev/ttyUSB0` or `COM3`; needed by every command that talks to the reader |
| `--json` | Print the result as one JSON object on stdout |
| `--timeout <ms>` | How long to wait for each reader reply (default 120000) |
| `--uid <hex>` | Tag UID for `bambu keys` |
| `--no-save` | `bambu read`: do not save the dump |
| `-h`, `--help` | Help |

Results go to stdout, log lines (progress, reader errors) to stderr. The
text output is for people and may change; scripts use `--json`. Options a
command does not use are ignored.

## Commands

| Command | Reader | Result keys with `--json` |
|---------|--------|---------------------------|
| `version` | no | `app`, `cli`, `protocol` |
| `capabilities` | no | `cli`, `commands`, `options`, `questions`, `exit_codes` |
| `ports` | no | `ports`: `name`, `location`, `description`, `manufacturer`, `vendor_id`, `product_id` |
| `info` | yes | `reader`: `device`, `firmware`, `protocol`, `mcu`, `max_line`, `commands`, `readers`, `encodings`, `events`, `options`; `update` (known chips only): `mcu_id`, `shipped_firmware`, `available` |
| `tag info` | firmware 12+ | `uid`, `type`, `atqa`, `sak`, `chip`, `magic`, `magic_checked`, `modes`: `mode`, `possible`, `note` |
| `tag analyse` | firmware 12+ | `tag`, `family`, `content`, `content_detail`, `reset`: `possible`, `steps`, `keeps`, `blockers`; `text`; MIFARE Classic: `sectors` (`sector`, `kind`, `key_a`, `key_b`, `access`), `sectors_open`, `block0_writable`; NTAG: `ntag` |
| `tag scan` | yes | `uid`, `type`, `sectors`: `sector`, `key`, `slot`, `read`, `write`; `writable` (firmware 20: tries the Bambu keys derived from the UID first) |
| `ntag details` | yes | `uid`, `type`, `pages`, `cc`, `lock`, `auth0`, `access`, `formatted`, `password_protected`, `read_only`, `ndef_capacity`, `ndef`: `found`, `valid`, `size`, `records`; `data` |
| `openspool read` | yes | `tag`, `protection` (`none`, `password`, `lock` or `null`), `data`: `type`, `brand`, `color_hex`, `min_temp`, `max_temp`, if set `color_name`, `material`, `weight`, `diameter`, `note` |
| `bambu read` | yes | `dump`: `uid`, `material`, `filament_name`, `variant_id`, `color_rgba`, `production_date`, `blocks` (64); `stored` (`not_saved`, `saved`, `already_stored`, `differs`, `save_failed`); `path` |
| `bambu keys` | no | `uid`, `keys_a` (16) |

`tag analyse` does not use stored tag passwords yet. `bambu read` saves a
new dump to the own scans like the app.

## JSON and exit codes

```json
{"cli":1,"command":"tag info","status":"ok","result":{"uid":"3A1C6DAE"}}
{"cli":1,"command":"tag info","status":"error","code":"no_tag","message":"No tag found"}
```

`code` is stable, `message` is translated. Codes:

- usage: `missing_argument`, `unknown_command`, `unknown_option`, `invalid_argument`;
- reader: `connect_failed`, `not_identified`, `not_supported`, `no_answer`, `busy`;
- tag and flow: the reader's error codes ([PROTOCOL.md](../firmware/PROTOCOL.md),
  e.g. `no_tag`, `wrong_tag`, `read_failed`), `no_data`, `invalid_data`,
  `unexpected_reply`, `failed`.

| Exit code | Meaning |
|-----------|---------|
| 0 | OK |
| 1 | Failed (tag or flow) |
| 2 | Wrong call (usage codes) |
| 3 | Refused: write check or a question answered with no (write commands) |
| 4 | Reader: port, identification, firmware |

Write commands will ask before risky steps by a stable question ID (e.g.
`magic-cuid`, `lock-permanent`); `capabilities` lists them.

## Compatibility rule

Like the [reader protocol](../firmware/PROTOCOL.md#compatibility-rule), the
interface changes only compatibly in both directions, from its first
release on.

- Allowed: new commands, new optional options, new JSON keys, new codes, new
  question IDs, new values in open lists (`mode`, `family`, `content`, `kind`,
  `stored`).
- Not allowed: removing or renaming a command, option, JSON key, code, exit
  code or question ID, changing its meaning, type or unit, making an option
  required, changing what a command does by default.
- Old CLI, new script: the script checks `capabilities`. An unknown command
  or option ends with exit code 2 and `unknown_command` or `unknown_option`;
  the CLI never does something else instead.
- Programs that read the JSON ignore unknown keys.
- An existing command gets a new question only where it refused before or
  behind a new option; an older script would not know the question and stop
  where it ran before.
- Every addition raises the `cli` level. The text output is not covered.
- The CLI works with every reader firmware the app supports. App and CLI
  share settings; their keys are only added, never given a new meaning.

`tst_cli` checks that every promised command, option and JSON key is still
there.

## Settings and data

As in the app: settings, own scans, the dump collection and filament database
next to the program, the language setting and the environment variables
listed under [Tests](../README.md#tests).
