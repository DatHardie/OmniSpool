# OmniSpool command line

`omnispool-cli` runs OmniSpool's flows without the window, for scripts,
other front ends and tests. It uses the same core as the app and the same
settings, data and translations.

This document describes interface level 27. What is tested on hardware:
[Test status](test-status.md).

## Contents

- [Usage](#usage)
- [Options](#options)
- [Commands](#commands)
- [Results](#results)
- [Codes and exit codes](#codes-and-exit-codes)
- [Questions](#questions)
- [Compatibility rule](#compatibility-rule)
- [Settings and data](#settings-and-data)

## Usage

```bash
omnispool-cli [options] <command> [argument]
omnispool-cli --port /dev/ttyUSB0 --json openspool read
omnispool-cli --port /dev/ttyUSB0 --json --uid 3A1C6DAE tag reset --confirm reset
omnispool-cli --json passwords export backup.json --passphrase-stdin
```

Results go to stdout, log lines (progress, reader errors) to stderr. The
text output is for people and may change; scripts use `--json`.

Groups: `tag` works with every tag, `classic`, `type2` and `type5` with one
tag family (the value of `family` in the results), `openspool`, `openprinttag`, `tigertag` and
`bambu` with one format, `database` with the data OmniSpool can update.

## Options

Valid for every command:

- `-p`, `--port <name>`: the reader. Every command that talks to the reader needs it.
  - Serial port: e.g. `/dev/ttyUSB0` or `COM3`.
  - In the network: `wifi:NAME` with its name, `wifi:ADDRESS` or `wifi:ADDRESS:PORT`, `wifi` for the only one there.
- `--reader-password-stdin`: read the access password of a reader in the network from the first line of stdin;
  for `wifi protect` the new one.
  - After a login and after `wifi protect` its key is saved in the system keychain and the option no longer needed.
  - Without a matching key such a reader ends with `login_needed`.
- `--json`: print the result as one JSON object on stdout. `--help` stays text.
- `--reply-timeout <ms>`: how long to wait for each reader reply, besides the wait for a tag. Default 120000,
  at most 600000.
- `--confirm <id>`: answer yes to this question (see [Questions](#questions)). Repeatable.
- `-h`, `--help`: help.

Valid for the commands named; any other command refuses them with
`invalid_argument`, so that a guard such as `--uid` never only seems to
work.

### Options for reading a tag

For all commands that read a tag:

- `--uid <hex>`: only this tag. Another one ends with `tag_mismatch`, nothing is written.
  - 4, 7, 8 or 10 bytes; lower case and separators are fine.
  - `bambu keys` takes it, too, and requires it.
  - With it, `spoolman link` and `spoolman find` need no reader, and `--wait` and `--reader-setting` have no effect
    there.
- `--wait <ms>`: how long to wait for a tag, 100 to 60000. Default 10000.
- `--reader-setting <value>`: send this reader setting first (`cfgset`, see
  [PROTOCOL.md](../firmware/PROTOCOL.md#device-settings)).
  - Also for `reader info` and `reader send`.
  - Not on 8-bit AVR boards (`not_supported`).
  - Examples: `mfrc522,i2c,addr=40`, `pn532,spi,ss=15`, `clrc663,i2c,addr=43`, `pn5180,spi,ss=15,busy=16,rst=0`,
    `pn7160,i2c,addr=40,irq=16,rst=0`, `st25r3916,i2c,addr=80`.

### Options for writing a tag

- `--data <file|->`: the data as JSON, `-` for stdin.
  - `openspool write`: the keys of `openspool read`, also its whole `--json` output.
  - `openprinttag write`: see [OpenPrintTag data](#openprinttag-data).
  - `tigertag write`: see [TigerTag data](#tigertag-data).
- `--type`, `--brand`, `--color-hex`, `--min-temp`, `--max-temp`, `--color-name`, `--material`, `--weight`,
  `--diameter`, `--note` (`openspool write`): the fields. They win over `--data`.
- `--clear` (`openprinttag write`): new spool. Empties main and aux before writing.
  - A tag that held data gets a new `instance_uuid` unless `--data` names one.
  - Fields in `--data` are written with it, too, also `consumed_weight`: leave it out for a full spool.
- `--protect keep|none|password|lock` (`openspool write`, `openprinttag write`): protection after writing.
  - `keep` (default) leaves it as it is; a protected tag then needs its password.
  - Only `none` removes a password.
  - `openprinttag write`: `password` and `lock` on ICODE SLIX2 only.
- `--password <name>` (`openspool write`, `openspool unprotect`, `openprinttag write`, `openprinttag unprotect`):
  a password saved in the system keychain.
- `--password-stdin` (the same four commands): instead of `--password`, read it from stdin, for this call only.
  - 12 hex digits (PWD and PACK), or 8 with PACK `0000`. OpenPrintTag uses the first 8.
  - With `--protect password`, `FFFFFFFF` is an `invalid_argument`: tags are delivered with it.
- `--source-uid <hex>` (`tag clone`): read only this tag as the source. `--uid` names the target.
- `--block <n>` (`type5 write`): the block.
- `--hex <bytes>` (`type5 write`): its new content, exactly one block; spaces, colons and dashes are fine.

### Options for Bambu Lab and TigerTag

- `--no-save` (`bambu read`): do not save the dump.
- `--dump <uid>` (`bambu clone`): this dump. A FUID tag whose clone stopped halfway takes only the dump of its UID.
- `--material`, `--variant` (`bambu clone`): instead of `--dump`, a random dump of this filament. The variant is type and
  color as in the app with ` / ` between them, e.g. `--material PLA --variant "PLA Basic / Black"`.
  A FUID tag whose clone stopped halfway gets the dump of its UID.
- `--brand` (`tigertag products`): name of the brand as in `tigertag lists`, upper or lower case.

### Options for Spoolman

- `--server <url>`, `--user <name>` (all `spoolman` commands): Spoolman server and user (HTTP basic
  authentication). Default: as saved by the app.
- `--spoolman-password-stdin` (all `spoolman` commands): read the Spoolman password from stdin, for this call.
  Without it: the one the app saved in the keychain, only for the server it was entered for.
- `--spool <id>` (`spoolman link`, `spoolman unlink`): the spool.
- `--archived` (`spoolman list`): include archived spools.

### Options for the firmware

- `--board <id>` (`firmware check`, `firmware flash`): board ID, e.g. `esp8266_d1mini`.
  - Needed when the reader does not report it or several boards fit; `missing_argument` then names them.
  - The message for an unknown ID lists all.
- `--file <path>` (`firmware flash`): this file instead of the shipped firmware.
- `--release` (`firmware check`, `firmware flash`): the firmware of the latest release on GitHub.
- `--url <address>` (`firmware check`, `firmware flash`): any other firmware file. http or https, ends with `.bin`,
  at most 200 characters, no spaces or user name.

With `--release` and `--url` the reader loads the firmware itself over Wi-Fi. Only one of the two is allowed, and
neither goes with `--board` or `--file`.

### Options for Wi-Fi and passwords

- `--ssid <name>` (`wifi join`): the network, 2.4 GHz.
- `--wifi-password-stdin` (`wifi join`): read its password from stdin. Without it: an open network.
- `--generate` (`passwords add`): random password.
- `--passphrase-stdin` (`passwords export`, `passwords import`): read the export password from stdin.
- `--for-device` (`passwords export`): a file the LCDWIKI ES3C40P can import.
  - Export password of 12 to 128 ASCII characters, names of at most 64 bytes.
  - The device has room for 47 passwords with one tag each, more with short names.
  - It is easier to crack than a normal export.
- `--password <name>`, `--all` (`passwords send`): one saved password, or all of them.

### Secrets on stdin

No option takes a password as its value: other users and the shell history
would see it. `reader send` gets a line that holds a password or key from
stdin, too: `reader send -`. In a terminal the CLI asks for each password and
for the line of `reader send -`, also when stderr is redirected, and does not
show what you type. It asks twice for the password of `--protect password`,
`passwords add`, `passwords export` and `wifi protect`. With
stdin redirected it reads each of them once, from one line.

## Commands

| Group | Commands | Needs the reader |
|-------|----------|------------------|
| [General](#general-commands) | `version`, `capabilities`, `ports` | no |
| [`reader`](#reader-commands) | `info`, `send` | yes |
| [`tag`](#tag-commands) | `info`, `analyse`, `reset`, `clone` | yes |
| [`classic`](#classic-type2-and-type5-commands) | `scan` | yes |
| [`type2`](#classic-type2-and-type5-commands) | `details` | yes |
| [`type5`](#classic-type2-and-type5-commands) | `details`, `write` | yes |
| [`openspool`](#openspool-commands) | `read`, `write`, `unprotect` | yes |
| [`openprinttag`](#openprinttag-commands) | `read`, `write`, `unprotect` | yes |
| [`tigertag`](#tigertag-commands) | `read`, `write` | yes |
| | `products`, `lists` | no |
| [`database`](#database-commands) | `status`, `update` | no |
| | `send` | yes |
| [`bambu`](#bambu-commands) | `read`, `clone` | yes |
| | `keys` | no |
| [`spoolman`](#spoolman-commands) | `check`, `list`, `unlink` | no |
| | `link`, `find` | without `--uid` |
| | `send` | yes |
| [`firmware`](#firmware-commands) | `check` | yes |
| | `flash` | [see below](#firmware-flash) |
| [`wifi`](#wifi-commands) | `search` | no |
| | `status` | yes |
| | `join`, `forget`, `protect`, `unprotect` | over USB |
| [`passwords`](#passwords-commands) | `list`, `add`, `remove`, `export`, `import` | no |
| | `send` | yes |

In the lists below, the first line of each command names its result keys with `--json`. The points under it
explain the command and its keys.

### General commands

- **`version`**: `app`, `cli`, `protocol`
- **`capabilities`**: `cli`, `commands`, `options`, `command_options`, `questions`, `confirm_required`, `exit_codes`
  - `command_options`: command → its options besides the general ones
- **`ports`**: `ports`
  - `ports`: `name`, `location`, `description`, `manufacturer`, `vendor_id`, `product_id`

### `reader` commands

- **`reader info`**: `reader`, `board`, `shipped_firmware`, `update_available`
  - `reader`: `device`, `firmware`, `protocol`, `supported`, `mcu`, `board`, `max_line`, `max_data`, `commands`,
    `readers`, `chips`, `events`
  - `board` in `reader`: only firmware built with a board ID, else `null`
  - `readers` in `reader`: one per slot, with `chip`, `version`, `rf`, `raw`, `bus`
  - `board`, `shipped_firmware`, `update_available`: as in `firmware check`
- **`reader send <json|->`**: `reply`
  - Sends the line as given, without any check of OmniSpool. `-` reads it from stdin.
  - `reply`: the reader's first reply, also an error reply

### `tag` commands

- **`tag info`**: `tag`, `modes`
  - `modes`: `mode`, `possible`, `note`
- **`tag analyse`**: `tag`, `content`, `content_detail`, `type_mismatch`, `reset`, `text`, and the details under the
  name of the family (see [Results](#results))
  - `reset`: `possible`, `steps`, `keeps`, `blockers`
- **`tag reset`**: `tag`, `steps`, `keeps`, `warnings`
  - `warnings`: e.g. an old password of an ICODE SLIX2 that could not be removed
- **`tag clone`**: `source`, `tag`, `method`, `uid_cloned`, `written`, `verified`, `notes`
  - Reads the source, then waits until it is taken away and the target is placed (see [below](#tag-clone)).
  - `tag`: the target as found before writing
  - `method`: `memory` (the UID stays), `cuid`, `fuid`, `gen1` or `gen4`
  - `written`: `false` if the target held the same content already
  - `notes`: what the clone does not have, as text

### `classic`, `type2` and `type5` commands

- **`classic scan`**: `tag`, `sectors`, `sectors_writable`
  - **Writes** the first block of each sector back unchanged to test writing. Checked before like every write.
  - `sectors`: `sector`, `key`, `slot`, `read`, `write`
- **`type2 details`**: `tag` and the keys of `type2` (see [Results](#results))
- **`type5 details`**: `tag` and the keys of `type5` (see [Results](#results))
- **`type5 write`**: `tag`, `block`, `before`, `data`
  - Writes one block with WRITE SINGLE BLOCK and reads it back. Needs `--block` and `--hex`.
  - `before`: the old content of the block
  - Refuses locked blocks, unreadable ones, blocks a password protects and blocks whose lock status the tag does
    not tell.
  - Refuses blocks above 255 and block 79 of an ICODE SLIX2 (a counter).
  - Refuses an ICODE SLIX2 that does not tell its protection.

### `openspool` commands

- **`openspool read`**: `tag`, `protection`, `data`
  - `protection`: `none`, `password`, `lock` or `null`. MIFARE Classic: the strongest of all sectors.
  - `data`: `type`, `brand`, `color_hex`, `min_temp`, `max_temp`, `color_name`, `material`, `weight` (g),
    `diameter` (mm), `note`
- **`openspool write`**: `tag`, `protection`, `warnings`
- **`openspool unprotect`**: `tag`

### `openprinttag` commands

- **`openprinttag read`**: `tag`, `data`, `unknown_fields`, `uuids`, `uri`, `regions`, `protection`
  - `data`: `meta`, `main`, `aux` (see [OpenPrintTag data](#openprinttag-data))
  - `uuids`: `brand_uuid`, `material_uuid`, `package_uuid`, `instance_uuid`. From the tag or derived, else `null`.
  - `uri`: first URI record or `null`
  - `regions`: `meta`, `main`, `aux`, each with `offset`, `size`, `used`
  - `size` in `regions`: `null` when the region overlaps another one or lies outside the data. It is not
    writable then.
  - `protection`: `none`, `password`, `lock` or `null`
- **`openprinttag write`**: `tag`, `initialized`, `blocks_written`, `protection`, `warnings`
  - Needs `--data` (see [below](#openprinttag-write)).
  - `initialized`: `true` if the tag was set up anew
- **`openprinttag unprotect`**: `tag`, `warnings`
  - Removes the password protection of an ICODE SLIX2.
  - `warnings`: e.g. privacy and destroy passwords that could not be changed

### `tigertag` commands

- **`tigertag read`**: `tag`, `signature`, `data`
  - `signature`: `valid` (certified TigerTag+ of a manufacturer), `none` or `invalid` (not made for this tag)
  - `data`: see [TigerTag data](#tigertag-data)
- **`tigertag write`**: `tag`, `data`, `warnings`
  - Needs `--data`. Writes NTAG213, NTAG215 and NTAG216 without a password. The tag is never signed.
  - `data`: as written
- **`tigertag products`**: `brand`, `products`
  - Needs `--brand`.
  - `products`: each like `data`, without what only a tag has: `date` and `message` are `null`
- **`tigertag lists`**: `materials`, `aspects`, `brands`
  - `materials`, `aspects`: names
  - `brands`: `name`, `products` (number)

### `database` commands

Names: `openspool`, `openprinttag`, `tigertag`, `bambu`.

- **`database status`**: `databases`
  - `databases`: `name`, `date` (of the data, `null`: not there), `products` (not `bambu`)
- **`database update <name>`**: `name`, `date`, `products` (not `bambu`), `changed`
  - Loads what is newer from the original projects. On an error the old data stays.
  - `changed`: `false` if it was up to date
- **`database update all`**: `databases`, each as above
  - After an error it goes on with the next one, but not without a connection; the first error is reported.
- **`database send <name|all>`**: `databases`
  - Loads newer data first, unless the display has it already, and copies what is newer than on the microSD card to a
    display board.
  - `all` also sends databases of tag types that are not on the start screen of the display.
  - What it cannot load it sends as it is here; it reports the error only if that is not newer than on the card.
  - Ctrl+C stops it; whole databases stay.
  - `databases`: `name`, `date` (of the data on the display), `sent` (`false`: the display had it already)

### `bambu` commands

- **`bambu read`**: `tag`, `dump`, `stored`, `file`
  - `dump`: `uid`, `material`, `filament_name`, `variant_id`, `color_rgba`, `production_date`, `blocks` (64)
  - `stored`: `not_saved`, `saved`, `already_stored`, `differs` or `save_failed`
  - `file`: of a new scan
- **`bambu clone`**: `dump_uid`, `tag`, `method`, `verified`, `ams`
  - `tag`: as found before writing
  - `method`: `cuid`, `fuid`, `ufuid` or `gen4`
  - `ams`: `safe`, `writable`, `no_result`, `skipped` or `not_checked`
- **`bambu keys`**: `uid`, `keys_a` (16)

### `spoolman` commands

- **`spoolman check`**: `server`, `version`, `tags_supported`, `minimum_version`
- **`spoolman list`**: `spools`
  - `spools`: `id`, `filament`, `remaining_weight`, `archived`, `tags`
  - `filament` in `spools`: `id`, `name`, `vendor`, `material`, `color_hex` (several colors separated by commas)
- **`spoolman link`**: `uid`, `spool_id`, `moved_from`
  - `moved_from`: `spool_id` or `filament_id`, or `null`
- **`spoolman unlink`**: `spool_id`, `unlinked`
- **`spoolman find`**: `uid`, `spool`, `filament`
  - `spool`: as in `spoolman list`, or `null`
  - `filament`: as there, with `tags`, or `null`
  - Exit code 0 also without a link.
- **`spoolman send`**: `server`, `user`, `password_sent`
  - Saves the Spoolman server and login on the LCDWIKI ES3C40P, with its microSD card inserted, and replaces those
    saved there. Asks the server nothing.
  - Confirm it on the screen of the board within 60 seconds.
  - `user`: `null` if there is none

### `firmware` commands

- **`firmware check`**: `board`, `reader_firmware`, `reader_protocol`, `shipped_firmware`, `shipped_protocol`,
  `update_available`; with `--release` or `--url` also `web_firmware`, `web_bytes`
  - `shipped_firmware`, `shipped_protocol`: `null` if none is shipped
  - `update_available`: `false` if the reader reports no firmware version
  - `web_firmware`: `null` if the file has no description
- **`firmware flash`**: `board`, `file`, `shipped_firmware`, `port`, `reader_firmware`, `verified`; with `--release`
  or `--url` only `web_firmware`, `reader_firmware`, `verified`
  - `shipped_firmware`: `null` for an own file
  - `web_firmware`: as in `firmware check`
  - More [below](#firmware-flash).

### `wifi` commands

- **`wifi search`**: `readers`
  - Takes about 4 s.
  - `readers`: `port` (for `--port`), `name`, `address`, `mcu`, `board`, `firmware`, `protocol`, `protected`
  - `mcu`, `board`, `firmware`, `protocol`: `null` if not told
- **`wifi status`**: `ssid`, `name`, `address`, `protected`
  - `ssid`: `null` if there is no network
  - `address`: `null` if not connected now
  - `protected`: has an access password
- **`wifi join`**: as `wifi status`
  - The reader keeps the network and its password, readable for anyone who has the board.
  - Stored only if it could be joined.
- **`wifi forget`**: no keys
  - Removes the access password, too.
- **`wifi protect`**: as `wifi status`
  - Sets the access password for programs in the network, 8 to 63 bytes. Needs `--reader-password-stdin`.
- **`wifi unprotect`**: as `wifi status`
  - Removes the access password.

### `passwords` commands

- **`passwords list`**: `passwords` (names only), `persistent`
- **`passwords add <name>`**: `name`
  - Reads the password from stdin like `--password-stdin`. `FFFFFFFF` is refused.
- **`passwords remove <name>`**: `name`
- **`passwords export <file>`**: `file`, `count`
  - Never overwrites a file.
- **`passwords import <file>`**: `added`, `renamed`
- **`passwords send`**: `count` (sent), `added`, `renamed`
  - Saves passwords on the LCDWIKI ES3C40P, with the UIDs of their tags. Needs `--password` or `--all`.
  - Confirm it on the screen of the board within 60 seconds.
  - With `--all` one name the board cannot store (longer than 64 bytes or with control characters) ends it with
    `invalid_argument`. Nothing is sent.

### Checks before writing

Every command that writes onto a tag runs the read-only tag analysis first
and refuses without a write command when the tag does not fit (exit code 3),
like the app; only `reader send` does not. `tag analyse` and `tag reset`
try the saved password linked to the UID (NFC-V tags: only `tag reset`, the
analysis tells `possible` if one is saved); `openspool write` and
`openspool unprotect` also try the given one. `tag clone` and `tag reset`
refuse an NTAG whose password is not saved. `openspool write` reports
mismatches of filament type and material or of colour and colour code, and
an NTAG that is no NXP original, as warnings (stderr and `warnings`); they
do not stop it. `openprinttag write` does the same for an ICODE SLIX2 that is
no NXP original.

### `openprinttag write`

`openprinttag write` changes only the fields given and keeps all others,
also those OmniSpool does not know; with `--clear` it starts from empty main
and aux sections, after the question `openprinttag-replace` if the tag holds
data. A blank tag is set up for OpenPrintTag; a tag with other
content, or whose OpenPrintTag regions are too small or overlap, only after the
question `openprinttag-overwrite`. Only the blocks that change are written.
Missing recommended fields and values that contradict each other (e.g. a
preheat temperature above the lowest print temperature) are `warnings`, not
errors. A lowest temperature above the highest, a negative value, or 0 for a
net weight, length, density, filament or nozzle diameter or print
temperature ends with `invalid_argument`; if the other temperature is the one
on the tag, with `refused`.

### `tag clone`

`tag clone` needs both tags one after the other: when it logs "swap the
tags" on stderr, take the source away and place the target. It waits up to
60 s for that, or as long as `--wait` says; without a new tag it ends with
`no_tag`. It overwrites a target that holds data, if every sector or block
can be written, and refuses it otherwise. Started again with the same two
tags it writes only what is missing.

### `firmware flash`

`firmware flash` needs the port of the board, except for boards flashed over
their boot loader drive or DFU (UF2 boards, `ra4m1`).
Without `--board` it asks the reader for its chip; with `--board` and a port
the firmware goes through it asks for its `board` (no answer within about
10 s: it flashes all the same; a reader in the network: `connect_failed`). A reader that reports a `board` gets only that
board's firmware, in `firmware check` too: another `--board` is
`invalid_argument`, a board this program does not know or that does not fit
the reported `mcu` `not_supported`. It writes the firmware,
opens the port again and compares the reported version (`version_mismatch`
if it differs). If the reader cannot be reached again, the firmware is
written all the same: `verified` is `false` and `reader_firmware` `null`.
For an own file `verified` is `null`; with `--release` or `--url` also if the file tells no version or the one
the reader had before.

With `--release` or `--url` the reader needs a firmware with `fwload` in `commands`
([updates over Wi-Fi](building.md#updates-over-wi-fi)), else `not_supported`, and a network (`wifi join`), else `wifi_failed`.
It loads the firmware, also an older one or the same again, and restarts; the command then
compares the version.

### Cancelling with Ctrl+C or `SIGTERM`

Ctrl+C or `SIGTERM` while `firmware flash` writes, or while `database update` or `database send` runs, cancels it and
still prints the result, code `cancelled`. A reader that
takes the firmware itself, over USB or Wi-Fi, keeps the one before; a flash tool may leave the board without working
firmware. When a reader that takes the firmware itself has the last byte, it is too late to cancel: the firmware is
installed. The reader gives up an upload over USB after 10 seconds.

Once a command that writes, resets or clones a tag has sent its first write, Ctrl+C or `SIGTERM` lets the running step
end, sends no further one and still prints the result: a code for a partly written tag ([below](#codes-and-exit-codes)),
or `ok` if everything was written already. `classic scan` and `reader send` send a single command and end at once.

After such a result the program ends by the signal on Linux and macOS (130 or 143 in a shell), on Windows with the
exit code of the result. A second Ctrl+C or `SIGTERM` ends it at once, as the first one does everywhere else.

### Reader chips and old firmware

NFC-V tags (ISO 15693) need a reader chip with `15693` in `rf` (so far the
PN5180, the CLRC663, the PN7150 and the PN7160). With one, every command
that reads a tag looks for ISO 14443-A and ISO 15693 tags in turns; without
one the `type5` and `openprinttag` commands end with `not_supported`.

Readers with firmware before 32 only work with `reader info`,
`firmware check` and `firmware flash`; every other command ends with
`firmware_too_old`.

### Readers in the network

ESP boards stay in the network that `wifi join` stored; every command then works without a cable:

```bash
omnispool-cli --port /dev/ttyUSB0 wifi join --ssid Home --wifi-password-stdin
omnispool-cli wifi search
omnispool-cli --port wifi:omnispool-1a2b3c tag info
omnispool-cli --port wifi:omnispool-1a2b3c firmware flash --file OmniSpool.ino.merged.bin
```

- `firmware flash` sends the firmware to the running one; nothing else can be flashed that way
  (`not_supported`). `--board` only checks that it is this board. An ESP8266 takes `OmniSpool.ino.bin`, the
  others the complete image `OmniSpool.ino.merged.bin`.
- The search does not get behind a router. The address of a reader is remembered when a command reaches it
  while it is in its network, also over USB (`wifi status` then shows its `address`); `wifi:NAME` then finds it
  there, too.
- The traffic is not encrypted, the access password only keeps others from using the reader
  ([details](../firmware/PROTOCOL.md#login)). `wifi join`, `wifi forget`, `wifi protect`, `wifi unprotect`,
  `passwords send` and `spoolman send` therefore end with `not_supported` in the network.
- One program at a time in the network: the others get `connect_failed`. While a program uses the reader over
  USB, tag commands end with `busy`.

## Results

```json
{"cli":27,"command":"bambu keys","status":"ok","result":{"uid":"3A1C6DAE","keys_a":["…"]}}
{"cli":27,"command":"tag info","status":"error","code":"no_tag","message":"No tag on the reader."}
```

- One line, one object. `code` is stable, `message` is translated.
- Every key named above is always there. `null` means: nothing there, not
  known or not checked.
- Bytes are upper-case hex without separators, colors `RRGGBB` or
  `RRGGBBAA` without `#` (OpenPrintTag and TigerTag data: see below).
- `chip`, `note`, `text`, `steps`, `keeps`, `blockers` and `warnings` are
  texts for people and translated.

The object `tag` is the same in every result:

```json
{"uid":"3A1C6DAE","rf":"14a","family":"classic","type":"MIFARE_1K",
 "chip":"MIFARE Classic 1K","magic":["gen2"],"magic_checked":true,
 "nxp_original":null,
 "iso14443a":{"atqa":"0004","sak":"08","ats":null,"getver":null,"sig":null}}
```

- `rf`: air interface as in [PROTOCOL.md](../firmware/PROTOCOL.md#identification-and-capabilities).
  What belongs to it is in its own object: `iso14443a` for `14a`,
  `iso15693` for `15693`: `dsfid`, `afi`, `ic_reference`, `manufacturer`,
  `block_count`, `block_size`, `sig`.
- `family`: `classic` (MIFARE Classic), `type2` (NTAG, MIFARE Ultralight),
  `type5` (NFC-V) or `null`. It names the command group and the details in
  `tag analyse`.
- `type`: `MIFARE_MINI`, `MIFARE_1K`, `MIFARE_4K`, `NTAG213`, `NTAG215`,
  `NTAG216`, `ULTRALIGHT_NTAG` (another Type 2 tag), `ISO15693` (NFC-V) or
  `UNKNOWN`.
- `magic`: features from [select](../firmware/PROTOCOL.md#select); with
  `magic_checked` `false` the reader did not look for them.
- `nxp_original`: NTAG and ICODE SLIX2 only. `true`: valid NXP signature;
  `false`: no or an invalid signature, the tag may behave differently from
  an NXP chip; `null`: another tag, or the signature was not read (NTAG:
  firmware before 36, 8-bit AVR boards; ICODE SLIX2: `tag info`, which does
  not read the memory, or a reader error). `sig` in `iso14443a` or
  `iso15693` is the signature as read, `""` if the tag gave none (no answer
  or refused), `null` if not read.

`mode` in `tag info`: `spoolman_link`, `openspool_write`,
`openprinttag_write`, `tigertag_write`, `bambu_read`, `bambu_clone`.

Details of `tag analyse`, only for the family of the tag:

- `classic`: `sectors`: `sector`, `kind` (`unread`, `transport`, `mad`,
  `ndef`, `bambu`, `other`), `key_a`, `key_b`, `key_b_from_password` (`true`:
  key B is a saved password and therefore not shown), `access_bits`;
  `sectors_open`, `block0_writable`.
- `type2`: `pages`, `cc`, `lock`, `auth0` (first protected page, 255: none),
  `access`, `formatted`, `password_protected`, `read_only`, `ndef_capacity`,
  `ndef`: `found`, `valid`, `size`, `records` (`tnf`, `type`, `size`); `data`
  (user memory from page 4).
  `null` if the memory could not be read.
- `type5`: `block_size`, `blocks` (content of each block, `null`: not
  readable), `locked` (numbers of the locked blocks, `null`: the tag does not
  tell), `ndef` as above, `page_protection` (ICODE SLIX2: `pointer`, the first
  block of the upper page; `conditions`, hex as in NXP SL2S2602 Table 72;
  `locked`; else `null`). `null` if the memory could not be read.

`content`: `unknown`, `empty`, `openspool`, `ndef`, `bambu`, `partial`,
`openprinttag`, `tigertag`.

`type_mismatch` (`sak`, `atqa`): a magic MIFARE Classic tag whose block 0
claims another type.

### OpenPrintTag data

`data` of `openprinttag read` and `--data` of `openprinttag write` use the
JSON form of the OpenPrintTag reference tools
([`opt_json.schema.json`](https://github.com/prusa3d/OpenPrintTag/blob/main/utils/schema/opt_json.schema.json)),
not the color rule above: field names as in the specification, enums by name
(unknown ones as numbers), colors `#rrggbb` or `#rrggbbaa`, UUIDs as text,
timestamps as UNIX seconds. `unknown_fields` holds fields OmniSpool does not
know, has a value it does not accept for writing, or holds twice, key and
value as CBOR in lower-case hex. They go back unchanged with `--data`.

`--data` takes `data` (`main`, `aux`; `meta` is ignored, the layout stays),
`unknown_fields` and `remove` (field names per region), as the reference tool
`rec_update.py` does, or the whole `--json` output of `openprinttag read`.
`null` removes a field; a field in `remove` and `data` gets the value from
`data`. Colors are also accepted in upper case or without `#`.

```json
{"data":{"main":{"material_class":"FFF","material_type":"PLA","brand_name":"Acme",
 "primary_color":"#ff0000","min_print_temperature":205},"aux":{"consumed_weight":120}}}
```

### TigerTag data

`data` of `tigertag read`; `--data` of `tigertag write` takes the same keys or
the whole `--json` output of `tigertag read`. Unknown keys are refused.

**Product**

- `kind`: `tigertag` (own values), `tigertag+` (a product of the database) or `init` (prepared, no data yet; not for
  writing)
- `product`: product number of a TigerTag+, else `null`. With `--data` it fills in all other keys; those given win.
- `series`, `name`, `sku`: of the product, from the database. `--data` ignores them.
- `type`: `filament`, `resin` or a number. Only `filament` can be written.

**Material, color and weight**

- `material`, `brand`, `aspect`, `aspect2`: names as in `tigertag lists`
- `material_id`, `brand_id`, `aspect_id`, `aspect2_id`: their numbers. In `--data` the number wins over the name.
- `colors`: one to three, `#RRGGBB`. Two or three need an aspect such as `Bicolor` or `Tricolor`.
- `alpha`: opacity, 0 to 255
- `weight`, `remaining`: g. Without `remaining` the spool is full.

**Printing and drying**

- `diameter`: 1.75 or 2.85 mm
- `min_temp`, `max_temp`, `bed_min_temp`, `bed_max_temp`, `dry_temp`: °C
- `dry_time`: h
- `td`: HueForge transmission distance, 1 to 100

**This tag**

- `message`: text of at most 28 bytes
- `date`: UTC, e.g. `2026-01-02T03:04:05Z`. Without it the time of writing.
- `tag_number`, `tag_count`: this tag and all tags of the spool, 1 to 15

`null`: not given. The keys from `diameter` to `td` are missing for anything
but filament. A new TigerTag needs at least `material`; without `brand` it is
`Generic`, without `diameter` 1.75 mm.

```json
{"product":3671725876,"message":"Shelf 3"}
{"material":"PLA","brand":"Prusament","aspect":"Matt","colors":["#112233"],"weight":1000,"min_temp":200,"max_temp":220}
```

## Codes and exit codes

| Exit code | Meaning |
|-----------|---------|
| 0 | OK |
| 1 | Failed |
| 2 | Wrong call |
| 3 | Refused, nothing written |
| 4 | Reader |

The same situation has the same code in every command.

**Failed (1)**, all codes that are not listed under 2, 3 or 4:

- tag: `no_tag` (none within `--wait`), `several_tags` (only one may lie on the reader), `wrong_tag`, `tag_lost`, `no_data`
  (empty, not formatted, no Bambu Lab tag, no OpenPrintTag or TigerTag data), `invalid_data`, and the other
  error codes of [PROTOCOL.md](../firmware/PROTOCOL.md#errors);
- after the first write command, so the tag may be partly written:
  `write_failed`, `verify_failed`, `protect_failed` (data written, password or
  lock not), `lock_incomplete` (data written, permanent lock stopped half
  way or its last step not confirmed: the same command again finishes it,
  or is refused as locked if the lock is complete. When `message` says to analyse the tag, its lock
  read back differently than written: the same command is refused as locked then,
  too, although the lock may not be complete; use `tag analyse`), `reset_failed`, `seal_failed`, `seal_unconfirmed`;
- `not_found`: no password, dump or spool of this name;
- Spoolman, `database update` and `database send`: `network`, `timeout`, `http`, `bad_reply`; Spoolman also
  `too_old`, `conflict`, the other two also `save_failed`, `no_memory` (too much data), `cancelled` (Ctrl+C);
  `no_database`: the data is missing;
- firmware: `no_esptool`, `no_flash_tool`, `no_firmware`, `flash_failed`,
  `version_mismatch`, `cancelled` (Ctrl+C); over Wi-Fi `wifi_failed`, `download_failed`,
  `update_refused` (no firmware there, not for this board, another version since the question, or it cannot be used); the firmware did not change;
- passwords: `no_keychain`, `no_passwords`, `password` (the keychain did not
  return, save or delete it; also `spoolman send`), `save_failed` (it could not be saved which password the tag
  gets; nothing written);
- `passwords send`, `spoolman send`, `database send`: `no_storage` (the board could not save it, e.g. without its
  microSD card); the first two also `cancelled` (stopped before the answer), `database send` also `write_failed` (card
  full) and `verify_failed` (arrived damaged);
- `failed`: anything else.

**Wrong call (2)**

- `missing_argument`
- `unknown_command`
- `unknown_option`
- `invalid_argument`

**Refused, nothing written (3)**

- `refused`: write check
- `declined`: question not confirmed
- `tag_mismatch`: another tag than `--uid`, or than checked
- `password_needed`: password missing or wrong
- `not_possible`
- `not_protected`
- `not_linked`: spool without tag
- `not_accepted`: not confirmed on the screen of the board

**Reader (4)**

- `connect_failed`
- `login_needed`: access password missing or wrong
- `not_identified`
- `firmware_too_old`
- `not_supported`
- `no_reader`: no reader chip answers
- `no_answer`
- `unexpected_reply`
- `busy`: the reader is in use; `database update` and `database send`: another OmniSpool program loads or sends
  databases

## Questions

Before risky steps the commands ask by a stable ID. In a terminal the
CLI asks; without one, or for the IDs marked *always*, only `--confirm <id>`
says yes. The question goes to stderr in every case, also when it is
confirmed. Without a yes nothing is written (exit code 3, code `declined`,
the message names the missing `--confirm`).

Each entry names the ID, its commands and what they ask before.

**Writing a tag**

- `openspool-overwrite` (`openspool write`): overwriting a tag that holds other data
- `openprinttag-overwrite` (`openprinttag write`): setting up a tag anew that holds other data or whose
  OpenPrintTag regions are too small or overlap. Their fields stay, except with `--clear`.
- `openprinttag-replace` (`openprinttag write --clear`): replacing all OpenPrintTag data of the tag
- `tigertag-overwrite` (`tigertag write`): overwriting a tag that holds other data
- `tigertag-signed`, *always* (`tigertag write`, `openspool write`, `tag clone`): overwriting a certified TigerTag+.
  Its signature is lost for good.
- `ntag-cc`, *always* (`openspool write`, `tag clone`): giving an NTAG its NDEF format (capability container,
  one-time programmable)
- `block-write` (`type5 write`): overwriting the block. The question shows old and new bytes.

**Protection of a tag**

- `lock-permanent`, *always* (`openspool write --protect lock`, `openprinttag write --protect lock`): locking
  the tag for good
- `protection-remove` (`openspool write --protect none`, `openprinttag write --protect none`): removing the
  password of the tag

**Reset, clone and scan**

- `reset` (`tag reset`): resetting the tag
- `reset-unrecoverable`, *always* (`tag reset`): resetting a tag whose content may be lost for good
- `tag-clone` (`tag clone`): overwriting the target. The question says whether the UID comes along.
- `sector-scan` (`classic scan`): trying keys on every sector and writing the first block of each back unchanged

**Magic tags**

- `magic-cuid` (`bambu clone`): writing a Gen 2/CUID tag. The AMS may ruin it. Its data is erased first.
- `magic-fuid`, *always* (`bambu clone`, `tag clone`): writing a FUID tag (UID once, for good). `bambu clone`
  erases its data first.
- `magic-ufuid`, *always* (`bambu clone`): writing and sealing a UFUID tag
- `magic-overwrite` (`bambu clone`): overwriting a Gen 4 tag that is not empty

**Spoolman**

- `plain-http` (`spoolman` commands except `spoolman send`): sending user name and password to an `http://` address
- `spoolman-move` (`spoolman link`): moving a tag that another spool or filament holds
- `spoolman-unlink` (`spoolman unlink`): unlinking all tags of the spool
- `spoolman-send` (`spoolman send`): sending the Spoolman server and login to the board, the password in clear text
  over USB

**Reader and passwords**

- `firmware-flash` (`firmware flash`): replacing the firmware on the controller
- `reader-send`, *always* (`reader send`): sending a command that skips every check
- `password-remove` (`passwords remove`): deleting a saved password
- `password-send` (`passwords send`): sending saved passwords to the board, in clear text over USB

A write asks at most one question before `lock-permanent`. Its text can name a
second effect, such as the password that goes; the `--confirm` of its own ID
covers both. So `lock-permanent` and `ntag-cc` of `openspool write` also cover
`tigertag-signed`. A tag whose password is missing ends with `password_needed`
before any question.

`capabilities` lists them in `questions` and `confirm_required`.

## Compatibility rule

Like the [reader protocol](../firmware/PROTOCOL.md#compatibility-rule), the
interface changes only compatibly in both directions, from its first
release on.

- Allowed: new commands, new optional options, new JSON keys, new codes, new
  question IDs, new values in open lists (`mode`, `rf`, `family`, `type`,
  `content`, `kind`, `stored`, `method`).
- Not allowed: removing or renaming a command, option, JSON key, code, exit
  code or question ID, changing its meaning, type or unit, making an option
  required, changing what a command does by default.
- Old CLI, new script: the script checks `capabilities`. An unknown command
  or option ends with exit code 2 and `unknown_command` or `unknown_option`,
  a known option the command does not use yet with `invalid_argument`; the
  CLI never does something else instead.
- Programs that read the JSON ignore unknown keys.
- An existing command gets a new question only where it refused before or
  behind a new option; an older script would not know the question and stop
  where it ran before.
- Every addition raises the `cli` level. The text output is not covered.
- App and CLI share settings; their keys are only added, never given a new
  meaning.

`tst_cli` checks commands, options, JSON keys and question IDs exactly, so
that none changes unnoticed.

## Settings and data

As in the app: settings, own scans, the databases next to the program or their newer updates, the language setting
and the environment variables listed under [Tests](development.md#tests).
