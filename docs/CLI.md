# OmniSpool command line

`omnispool-cli` runs OmniSpool's flows without the window, for scripts,
other front ends and tests. It uses the same core as the app and the same
settings, data and translations.

Interface level 10: reading, writing onto tags (OpenSpool, reset, Bambu
clone), Spoolman, firmware, saved passwords and the raw console. Level 1
(the commands that keep the content of a tag) was tested on Linux x86_64 with the NodeMCU
reader, firmware 19 and one Gen 2/CUID card (2026-12-12): every command,
including errors (no Bambu tag, no NTAG, wrong port); NTAG tags only
simulated. Level 2 tested the same way (2026-12-12): OpenSpool write, read
back, password from stdin, write without the password stopped, unprotect,
reset, Bambu clone onto the Gen 2/CUID card with `--confirm magic-cuid`
(verified, AMS check `writable`), and the refusals (`refused`, `declined`,
`tag_mismatch`). Locking and sealing (permanent) only with simulated tags.
Level 3 (2026-12-12): the Spoolman commands against Spoolman 0.27.1 in a
local container (check, spools, link with the UID from the reader, move
after `--confirm spoolman-move`, unlink, find, the refusals) and 0.26.1
(refused as too old); `firmware check` and `raw` (`ping`, `select`, an
unknown command, refused without `--confirm raw`) on the NodeMCU; `firmware
flash` on the NodeMCU (firmware 20 written, port opened again, version
confirmed); the `passwords` commands with the system keychain (Secret
Service through QtKeychain): add, list, export, remove (refused without
`--confirm password-remove`), import (wrong export password refused, an
identical entry not added twice). Level 4 (2026-12-12) adds `type_mismatch`
to `tag analyse` for a magic card whose block 0 claims another type
(firmware 21); reader errors inside flow messages are now translated. Level
4 was tested with firmware 21 (2026-12-12): `tag analyse` and `tag reset`
on a card set to SAK 00/ATQA 0044, `firmware flash`. Level 5 adds
`firmware check` and `firmware flash` for the Arduino boards (`avr`,
`atmega2560`, `atmega32u4`, `atmega4809`, `ra4m1`, `ra4m1_wifi`) and the
error code `no_flash_tool`; not tested on hardware. Level 6 adds
`--reader-setting` and `bus` in `info` (firmware 23); tested with a
simulated reader only. Level 7 adds `firmware check` and `firmware flash`
for the maker boards (`samd21_feather_m0`, `samd21_qtpy_m0`,
`samd21_xiao`, `samd21_mkrwifi1010`, `samd21_nano33iot`,
`samd51_feather_m4`, `samd51_itsybitsy_m4`, `samd51_metro_m4`,
`nrf52840_feather`, `nrf52840_xiao`, `sam3x8e`, `stm32f401_blackpill`,
`stm32f411_blackpill`); boards with several of one chip are recognized by
the port's USB ID, otherwise `--mcu` is needed. Not tested on hardware.
Level 8 adds the toolhead boards (`stm32g0b1_fysetc_h36_v13`,
`stm32g0b1_btt_sb2209`, `stm32g0b1_btt_sb2240`, `stm32g0b1_btt_ebb36_v1`,
`stm32g0b1_btt_ebb42_v1`, `stm32g0b1_btt_ebb36_gen2`,
`stm32g0b1_btt_ebb42_gen2`, `stm32g0b1_ldo_nitehawk_sb_v2`,
`stm32g431_fysetc_h36_v2`, `stm32h723_btt_ebb_pro`,
`rp2040_mellow_sb2040_v3`, `rp2040_mellow_sb2040_v1`,
`rp2040_mellow_sht36_v3`, `rp2040_ldo_nitehawk_sb_v1`,
`rp2040_btt_sb2209_usb`, `rp2040_mks_thr`); where several boards share chip
and USB ID, `missing_argument` names them and `--mcu` chooses. Not tested
on hardware. Level 9: `openspool write` keeps the protection unless
`--protect` says otherwise, `tag analyse` uses the saved password, new code
`lock_incomplete`; tested with firmware 30 and one Gen 2/CUID tag
(2026-12-15) with passwords from stdin, saved passwords and
`lock_incomplete` only simulated. Level 10: needs reader firmware 32 (code
`firmware_too_old`, except for `info` and the `firmware` commands); `info`
has `supported`, `max_data` and `chips`, no longer `encodings` and
`options`; tested with firmware 32 and one Gen 2/CUID tag (2026-12-15).
Windows and macOS **not tested**.

## Usage

```bash
omnispool-cli [options] <command> [argument]
omnispool-cli --port /dev/ttyUSB0 --json openspool read
omnispool-cli --json passwords export backup.json --passphrase-stdin
```

| Option | Meaning |
|--------|---------|
| `-p`, `--port <name>` | Serial port of the reader, e.g. `/dev/ttyUSB0` or `COM3`; needed by every command that talks to the reader |
| `--json` | Print the result as one JSON object on stdout |
| `--timeout <ms>` | How long to wait for each reader reply (default 120000) |
| `--uid <hex>` | Tag UID for `bambu keys`, `spoolman link` and `spoolman find` (without it they read the tag on the reader) |
| `--no-save` | `bambu read`: do not save the dump |
| `--confirm <id>` | Answer yes to this question; repeatable (see [Questions](#questions)) |
| `--data <file\|->` | `openspool write`: OpenSpool data as JSON, `-` for stdin; the keys of `openspool read`, also its whole `--json` output |
| `--type`, `--brand`, `--color`, `--min-temp`, `--max-temp`, `--color-name`, `--material`, `--weight`, `--diameter`, `--note` | `openspool write`: the fields; they win over `--data` |
| `--protect keep\|none\|password\|lock` | `openspool write`: protection after writing. `keep` (default) leaves it as it is; a protected tag then needs its password. Only `none` removes a password |
| `--password <name>` | A password saved in the system keychain (by the app) |
| `--password-stdin` | Read a password (12 hex digits: PWD and PACK, or 8 with PACK `0000`) from stdin, for this call only |
| `--material`, `--variant` | `bambu clone`: random dump of this filament, as in the app |
| `--dump <uid>` | `bambu clone`: this dump |
| `--uid <hex>` | `bambu keys`: the UID; `tag reset`: reset only if this tag lies on the reader |
| `--server <url>` | Spoolman server; default: as saved by the app |
| `--user <name>` | Spoolman user name (HTTP basic authentication); default: as saved by the app |
| `--spoolman-password-stdin` | Read the Spoolman password from stdin, for this call; otherwise the one the app saved in the keychain |
| `--spool <id>` | `spoolman link`, `spoolman unlink`: the spool |
| `--archived` | `spoolman spools`: include archived spools |
| `--mcu <id>` | `firmware check`, `firmware flash`: microcontroller ID (e.g. `esp8266_d1mini`), when the reader does not report it |
| `--file <path>` | `firmware flash`: this file instead of the shipped firmware |
| `--reader-setting <value>` | Commands with a reader: send this reader setting first (`cfgset`, e.g. `mfrc522,i2c,addr=40`, `pn532,spi,ss=15`, `clrc663,i2c,addr=43`, `pn5180,spi,ss=15,busy=16,rst=0`, `pn7160,i2c,addr=40,irq=16,rst=0`, `st25r3916,i2c,addr=80`, see PROTOCOL.md); not on 8-bit AVR boards (`not_supported`) |
| `--generate` | `passwords add`: random password |
| `--passphrase-stdin` | `passwords export`, `passwords import`: read the export password from stdin |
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
| `info` | yes | `reader`: `device`, `firmware`, `protocol`, `supported`, `mcu`, `max_line`, `max_data`, `commands`, `readers` (`chip`, empty if none was found, `version`, `rf`, `raw`, `bus`), `chips`, `events`; `update` (known chips only): `mcu_id`, `shipped_firmware`, `available` |
| `tag info` | yes | `uid`, `type`, `atqa`, `sak`, `chip`, `magic`, `magic_checked`, `modes`: `mode`, `possible`, `note` |
| `tag analyse` | yes (uses the saved password linked to the UID, as `tag reset`) | `tag`, `family`, `content`, `content_detail`, `reset`: `possible`, `steps`, `keeps`, `blockers`; `text`; MIFARE Classic: `sectors` (`sector`, `kind`, `key_a`, `key_b` (`null`: a saved password, never printed), `access`), `sectors_open`, `block0_writable`; NTAG: `ntag`; magic MIFARE Classic tag whose block 0 claims another type: `type_mismatch` (`sak`, `atqa`) |
| `tag scan` | yes | `uid`, `type`, `sectors`: `sector`, `key`, `slot`, `read`, `write`; `writable` (tries the Bambu keys derived from the UID first). Tests writing by writing the first block of each sector back unchanged; checked before like every write |
| `ntag details` | yes | `uid`, `type`, `pages`, `cc`, `lock`, `auth0`, `access`, `formatted`, `password_protected`, `read_only`, `ndef_capacity`, `ndef`: `found`, `valid`, `size`, `records`; `data` |
| `openspool read` | yes | `tag`, `protection` (`none`, `password`, `lock` or `null`; MIFARE Classic: the strongest of all sectors), `data`: `type`, `brand`, `color_hex`, `min_temp`, `max_temp`, if set `color_name`, `material`, `weight`, `diameter`, `note` |
| `bambu read` | yes | `dump`: `uid`, `material`, `filament_name`, `variant_id`, `color_rgba`, `production_date`, `blocks` (64); `stored` (`not_saved`, `saved`, `already_stored`, `differs`, `save_failed`); `path` |
| `bambu keys` | no | `uid`, `keys_a` (16) |
| `openspool write` | yes | `tag`, `protection`, `warnings` |
| `openspool unprotect` | yes | `tag` |
| `tag reset` | yes | `tag`, `steps`, `keeps` |
| `bambu clone` | yes | `dump_uid`, `card` (as found before writing), `path` (`unknown`, `cuid`, `fuid`, `ufuid`, `gen4`), `verified`, `ams` (`safe`, `writable`, `no_result`, `skipped`, `not_checked`) |
| `spoolman check` | no | `server`, `version`, `tags_supported`, `minimum_version` |
| `spoolman spools` | no | `spools`: `id`, `filament`, `vendor`, `material`, `color_hex`, `remaining_weight` (or `null`), `archived`, `tags` |
| `spoolman link` | without `--uid` | `uid`, `spool_id`, `moved_from` (`spool_id` or `filament_id`, or `null`) |
| `spoolman unlink` | no | `spool_id`, `unlinked` |
| `spoolman find` | without `--uid` | `uid`, `spool` (as in `spoolman spools`) or `null`, `filament` (`id`, `name`, `vendor`, `material`, `tags`) or `null` |
| `firmware check` | yes | `mcu_id`, `reader_firmware`, `reader_protocol`, `shipped_firmware`, `shipped_protocol` (0: none shipped), `update_available` |
| `firmware flash` | port (not for UF2 boards, `ra4m1` and the Black Pill boards, flashed over their boot loader drive or DFU); reader only without `--mcu` | `mcu_id`, `file`, `firmware` (0: own file), `port`, `reader_firmware` (or `null`), `verified` |
| `passwords list` | no | `passwords` (names only), `persistent` |
| `passwords add <name>` | no | `name` |
| `passwords remove <name>` | no | `name` |
| `passwords export <file>` | no | `file`, `count` |
| `passwords import <file>` | no | `added`, `renamed` |
| `raw <json>` | yes | `reply`: the reader's first reply, also an error reply |

Every command that writes runs the read-only tag analysis first and refuses
without a write command when the tag does not fit (exit code 3, code
`refused`), like the app. `openspool write` prints mismatches of filament
type and material or of colour and colour code as warnings (stderr and
`warnings`); they do not stop it. Passwords are never taken from the
command line, where other users and the shell history would see them.

`bambu read` saves a new dump to the own scans like the app.

The Spoolman commands use the server and user the app saved and the
password from the keychain, like the app; `spoolman find` without a link
still ends with exit code 0 (`spool` and `filament` `null`). `firmware
flash` closes the reader, writes the firmware, opens the port again and
compares the reported version (code `version_mismatch` if it differs; no
check for an own file). `passwords` never prints a password or PACK;
`passwords add` reads 12 hex digits (PWD and PACK) or 8 (PWD; the PACK is
then `0000`, as in the app) from stdin, `passwords export` never overwrites a file.
`raw` sends the JSON as given, without any check of OmniSpool.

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
  `not_protected`, `not_linked` (spool without tag);
- Spoolman: `network`, `timeout`, `http`, `bad_reply`, `too_old`,
  `conflict`, `not_found`;
- firmware: `no_esptool`, `no_flash_tool` (level 5), `no_firmware`, `flash_failed`,
  `version_mismatch`;
- passwords: `no_keychain`, `no_passwords`;
- tag and flow: the reader's error codes ([PROTOCOL.md](../firmware/PROTOCOL.md),
  e.g. `no_tag`, `wrong_tag`, `read_failed`), `no_data`, `invalid_data`,
  `unexpected_reply`, `tag_changed`, `password`, `password_needed`,
  `write_failed`, `verify_failed`, `seal_failed`, `seal_unconfirmed`,
  `reset_failed`, `lock_incomplete` (data written, permanent lock stopped half
  way), `failed`.

| Exit code | Meaning |
|-----------|---------|
| 0 | OK |
| 1 | Failed (tag, flow, Spoolman server, firmware) |
| 2 | Wrong call (usage codes) |
| 3 | Refused, nothing written: write check, question not confirmed, reset not possible |
| 4 | Reader: port, identification, firmware |

## Questions

Before risky steps the commands ask by a stable ID. In a terminal the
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
| `plain-http` | `spoolman` commands | sending user name and password to an `http://` address | |
| `spoolman-move` | `spoolman link` | moving a tag that another spool or filament holds | |
| `spoolman-unlink` | `spoolman unlink` | unlinking all tags of the spool | |
| `firmware-flash` | `firmware flash` | replacing the firmware on the controller | |
| `password-remove` | `passwords remove` | deleting a saved password | |
| `raw` | `raw` | sending a raw command | always |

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
