# OmniSpool command line

`omnispool-cli` runs OmniSpool's flows without the window, for scripts,
other front ends and tests. It uses the same core as the app and the same
settings, data and translations.

Interface level 2: reading, and writing onto tags (OpenSpool, reset, Bambu
clone). Spoolman, firmware, passwords and the raw console follow
([ROADMAP](../ROADMAP.md)). Level 1 (the read-only commands) was tested on
Linux x86_64 with the NodeMCU reader, firmware 19 and one Gen 2/CUID card
(2026-12-12): every command, including errors (no Bambu tag, no NTAG,
wrong port); NTAG tags only simulated. Level 2 tested the same way
(2026-12-12): OpenSpool write, read back, password from stdin, write
without the password stopped, unprotect, reset, Bambu clone onto the Gen
2/CUID card with `--confirm magic-cuid` (verified, AMS check `writable`),
and the refusals (`refused`, `declined`, `tag_mismatch`). Locking and
sealing (permanent) only with simulated tags. Windows and macOS **not
tested**.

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
| `--confirm <id>` | Answer yes to this question; repeatable (see [Questions](#questions)) |
| `--data <file\|->` | `openspool write`: OpenSpool data as JSON, `-` for stdin; the keys of `openspool read`, also its whole `--json` output |
| `--type`, `--brand`, `--color`, `--min-temp`, `--max-temp`, `--color-name`, `--material`, `--weight`, `--diameter`, `--note` | `openspool write`: the fields; they win over `--data` |
| `--protect none\|password\|lock` | `openspool write`: protection after writing (default `none`) |
| `--password <name>` | A password saved in the system keychain (by the app) |
| `--password-stdin` | Read a password (12 hex digits: PWD and PACK) from stdin, for this call only |
| `--material`, `--variant` | `bambu clone`: random dump of this filament, as in the app |
| `--dump <uid>` | `bambu clone`: this dump |
| `--uid <hex>` | `bambu keys`: the UID; `tag reset`: reset only if this tag lies on the reader |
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
| `openspool write` | yes | `tag`, `protection`, `warnings` |
| `openspool unprotect` | yes | `tag` |
| `tag reset` | yes | `tag`, `steps`, `keeps` |
| `bambu clone` | yes | `dump_uid`, `card` (as found before writing), `path` (`unknown`, `cuid`, `fuid`, `ufuid`, `gen4`), `verified`, `ams` (`safe`, `writable`, `no_result`, `skipped`, `not_checked`) |

Every command that writes runs the read-only tag analysis first and refuses
without a write command when the tag does not fit (exit code 3, code
`refused`), like the app. `openspool write` prints mismatches of filament
type and material or of colour and colour code as warnings (stderr and
`warnings`); they do not stop it. Passwords are never taken from the
command line, where other users and the shell history would see them.

`tag analyse` does not use stored tag passwords yet. `bambu read` saves a
new dump to the own scans like the app.

## JSON and exit codes

```json
{"cli":1,"command":"tag info","status":"ok","result":{"uid":"3A1C6DAE"}}
{"cli":1,"command":"tag info","status":"error","code":"no_tag","message":"No tag found"}
```

`code` is stable, `message` is translated. Codes:

- usage: `missing_argument`, `unknown_command`, `unknown_option`, `invalid_argument`;
- reader: `connect_failed`, `not_identified`, `not_supported`, `no_answer`, `busy`, `not_ready`;
- refused, nothing written: `refused` (write check), `declined` (question
  not confirmed), `tag_mismatch` (`--uid` of another tag), `not_possible`,
  `not_protected`;
- tag and flow: the reader's error codes ([PROTOCOL.md](../firmware/PROTOCOL.md),
  e.g. `no_tag`, `wrong_tag`, `read_failed`), `no_data`, `invalid_data`,
  `unexpected_reply`, `tag_changed`, `password`, `password_needed`,
  `write_failed`, `verify_failed`, `seal_failed`, `seal_unconfirmed`,
  `reset_failed`, `failed`.

| Exit code | Meaning |
|-----------|---------|
| 0 | OK |
| 1 | Failed (tag or flow) |
| 2 | Wrong call (usage codes) |
| 3 | Refused, nothing written: write check, question not confirmed, reset not possible |
| 4 | Reader: port, identification, firmware |

## Questions

Before risky steps the write commands ask by a stable ID. In a terminal the
CLI asks; without one, or for the IDs marked *always*, only `--confirm <id>`
says yes. Without a yes nothing is written (exit code 3, code `declined`,
the message names the missing `--confirm`).

| ID | Command | Asks before | |
|----|---------|-------------|---|
| `lock-permanent` | `openspool write --protect lock` | locking the tag for good | always |
| `magic-cuid` | `bambu clone` | writing a Gen 2/CUID card (the AMS may ruin it) | |
| `magic-fuid` | `bambu clone` | writing a FUID card (UID once, for good) | always |
| `magic-ufuid` | `bambu clone` | writing and sealing a UFUID card | always |
| `reset` | `tag reset` | resetting the tag | |
| `reset-unrecoverable` | `tag reset` | resetting a tag whose content cannot be recreated | always |

`capabilities` lists them in `questions` and `confirm_required`.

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
