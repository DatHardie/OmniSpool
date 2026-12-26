# OmniSpool command line

`omnispool-cli` runs OmniSpool's flows without the window, for scripts,
other front ends and tests. It uses the same core as the app and the same
settings, data and translations.

This document describes interface level 26. What is tested on hardware:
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

| Option | Meaning |
|--------|---------|
| `-p`, `--port <name>` | Serial port of the reader, e.g. `/dev/ttyUSB0` or `COM3`, or a reader in the network: `wifi:NAME` with its name, `wifi:ADDRESS` or `wifi:ADDRESS:PORT`, `wifi` for the only one there. Needed by every command that talks to the reader |
| `--reader-password-stdin` | Read the access password of a reader in the network from the first line of stdin; for `wifi protect` the new one. After a login and after `wifi protect` its key is saved in the system keychain and the option no longer needed; without a matching key such a reader ends with `login_needed` |
| `--json` | Print the result as one JSON object on stdout; `--help` stays text |
| `--reply-timeout <ms>` | How long to wait for each reader reply, besides the wait for a tag (default 120000, at most 600000) |
| `--confirm <id>` | Answer yes to this question; repeatable (see [Questions](#questions)) |
| `-h`, `--help` | Help |

Valid for the commands named; any other command refuses them with
`invalid_argument`, so that a guard such as `--uid` never only seems to
work:

| Option | Commands | Meaning |
|--------|----------|---------|
| `--uid <hex>` | all that read a tag, `bambu keys` | Only this tag: another one ends with `tag_mismatch`, nothing is written. `spoolman link` and `spoolman find` then need no reader, and `--wait` and `--reader-setting` have no effect there; `bambu keys` requires it. 4, 7, 8 or 10 bytes; lower case and separators are fine |
| `--wait <ms>` | all that read a tag | How long to wait for a tag, 100 to 60000 (default 10000) |
| `--reader-setting <value>` | all that read a tag, `reader info`, `reader send` | Send this reader setting first (`cfgset`, e.g. `mfrc522,i2c,addr=40`, `pn532,spi,ss=15`, `clrc663,i2c,addr=43`, `pn5180,spi,ss=15,busy=16,rst=0`, `pn7160,i2c,addr=40,irq=16,rst=0`, `st25r3916,i2c,addr=80`, see [PROTOCOL.md](../firmware/PROTOCOL.md#device-settings)); not on 8-bit AVR boards (`not_supported`) |
| `--data <file\|->` | `openspool write` | OpenSpool data as JSON, `-` for stdin; the keys of `openspool read`, also its whole `--json` output |
| `--data <file\|->` | `openprinttag write` | OpenPrintTag data as JSON, `-` for stdin (see [below](#openprinttag-data)) |
| `--data <file\|->` | `tigertag write` | TigerTag data as JSON, `-` for stdin (see [below](#tigertag-data)) |
| `--brand` | `tigertag products` | Name of the brand as in `tigertag lists`, upper or lower case |
| `--clear` | `openprinttag write` | New spool: empty main and aux before writing; a tag that held data gets a new `instance_uuid` unless `--data` names one. Fields in `--data` are written with it, too, also `consumed_weight`: leave it out for a full spool |
| `--type`, `--brand`, `--color-hex`, `--min-temp`, `--max-temp`, `--color-name`, `--material`, `--weight`, `--diameter`, `--note` | `openspool write` | The fields; they win over `--data` |
| `--protect keep\|none\|password\|lock` | `openspool write`, `openprinttag write` | Protection after writing. `keep` (default) leaves it as it is; a protected tag then needs its password. Only `none` removes a password. `openprinttag write`: `password` and `lock` on ICODE SLIX2 only |
| `--password <name>` | `openspool write`, `openspool unprotect`, `openprinttag write`, `openprinttag unprotect` | A password saved in the system keychain |
| `--password <name>`, `--all` | `passwords send` | One saved password, or all of them |
| `--password-stdin` | `openspool write`, `openspool unprotect`, `openprinttag write`, `openprinttag unprotect` | Instead of `--password`: read it from stdin (12 hex digits: PWD and PACK, or 8 with PACK `0000`), for this call only. OpenPrintTag uses the first 8. With `--protect password`, `FFFFFFFF` is an `invalid_argument`: tags are delivered with it |
| `--no-save` | `bambu read` | Do not save the dump |
| `--dump <uid>` | `bambu clone` | This dump. A FUID tag whose clone stopped halfway takes only the dump of its UID |
| `--material`, `--variant` | `bambu clone` | Instead of `--dump`: random dump of this filament, as in the app. A FUID tag whose clone stopped halfway gets the dump of its UID |
| `--source-uid <hex>` | `tag clone` | Read only this tag as the source; `--uid` names the target |
| `--block <n>` | `type5 write` | The block |
| `--hex <bytes>` | `type5 write` | Its new content, exactly one block; spaces, colons and dashes are fine |
| `--server <url>`, `--user <name>` | `spoolman` commands | Spoolman server and user (HTTP basic authentication); default: as saved by the app |
| `--spoolman-password-stdin` | `spoolman` commands | Read the Spoolman password from stdin, for this call; otherwise the one the app saved in the keychain, only for the server it was entered for |
| `--spool <id>` | `spoolman link`, `spoolman unlink` | The spool |
| `--archived` | `spoolman list` | Include archived spools |
| `--board <id>` | `firmware check`, `firmware flash` | Board ID (e.g. `esp8266_d1mini`), when the reader does not report it or several boards fit; `missing_argument` then names them. The message for an unknown ID lists all |
| `--file <path>` | `firmware flash` | This file instead of the shipped firmware |
| `--release` | `firmware check`, `firmware flash` | The firmware of the latest release on GitHub, which the reader loads itself over Wi-Fi. Not with `--url`, `--board` or `--file` |
| `--url <address>` | `firmware check`, `firmware flash` | Any other firmware file, which the reader loads itself over Wi-Fi: http or https, ends with `.bin`, at most 200 characters, no spaces or user name. Not with `--release`, `--board` or `--file` |
| `--ssid <name>` | `wifi join` | The network, 2.4 GHz |
| `--wifi-password-stdin` | `wifi join` | Read its password from stdin; without: an open network |
| `--generate` | `passwords add` | Random password |
| `--passphrase-stdin` | `passwords export`, `passwords import` | Read the export password from stdin |
| `--for-device` | `passwords export` | A file the LCDWIKI ES3C40P can import: export password of 12 to 128 ASCII characters, names of at most 64 bytes. The device has room for 47 passwords with one tag each, more with short names. It is easier to crack than a normal export |

No option takes a password as its value: other users and the shell history
would see it. `reader send` gets a line that holds a password or key from
stdin, too: `reader send -`. In a terminal the CLI asks for each password and
for the line of `reader send -`, also when stderr is redirected, and does not
show what you type. It asks twice for the password of `--protect password`,
`passwords add`, `passwords export` and `wifi protect`. With
stdin redirected it reads each of them once, from one line.

## Commands

| Command | Reader | Result keys with `--json` |
|---------|--------|---------------------------|
| `version` | no | `app`, `cli`, `protocol` |
| `capabilities` | no | `cli`, `commands`, `options`, `command_options` (command → its options besides the general ones), `questions`, `confirm_required`, `exit_codes` |
| `ports` | no | `ports`: `name`, `location`, `description`, `manufacturer`, `vendor_id`, `product_id` |
| `reader info` | yes | `reader`: `device`, `firmware`, `protocol`, `supported`, `mcu`, `board` (only firmware built with a board ID, else `null`), `max_line`, `max_data`, `commands`, `readers` (one per slot: `chip`, `version`, `rf`, `raw`, `bus`), `chips`, `events`; `board`, `shipped_firmware`, `update_available` (as in `firmware check`) |
| `reader send <json\|->` | yes | `reply`: the reader's first reply, also an error reply. Sends the line as given, without any check of OmniSpool; `-` reads it from stdin |
| `tag info` | yes | `tag`, `modes`: `mode`, `possible`, `note` |
| `tag analyse` | yes | `tag`, `content`, `content_detail`, `type_mismatch`, `reset`: `possible`, `steps`, `keeps`, `blockers`; `text`, and the details under the name of the family (see below) |
| `tag reset` | yes | `tag`, `steps`, `keeps`, `warnings` (e.g. an old password of an ICODE SLIX2 that could not be removed) |
| `tag clone` | yes | `source`, `tag` (the target as found before writing), `method` (`memory`: the UID stays, `cuid`, `fuid`, `gen1`, `gen4`), `uid_cloned`, `written` (`false`: the target held the same content already), `verified`, `notes` (what the clone does not have, as text). Reads the source, then waits until it is taken away and the target is placed (see below) |
| `classic scan` | yes | `tag`, `sectors`: `sector`, `key`, `slot`, `read`, `write`; `sectors_writable`. **Writes** the first block of each sector back unchanged to test writing; checked before like every write |
| `type2 details` | yes | `tag` and the keys of `type2` (see below) |
| `type5 details` | yes | `tag` and the keys of `type5` (see below) |
| `type5 write` | yes | `tag`, `block`, `before` (its old content), `data`. Writes one block with WRITE SINGLE BLOCK and reads it back; needs `--block` and `--hex`. Refuses locked blocks, blocks a password protects, an ICODE SLIX2 that does not tell its protection, blocks whose lock status the tag does not tell, unreadable ones, blocks above 255 and block 79 of an ICODE SLIX2 (a counter) |
| `openspool read` | yes | `tag`, `protection` (`none`, `password`, `lock` or `null`; MIFARE Classic: the strongest of all sectors), `data`: `type`, `brand`, `color_hex`, `min_temp`, `max_temp`, `color_name`, `material`, `weight` (g), `diameter` (mm), `note` |
| `openspool write` | yes | `tag`, `protection`, `warnings` |
| `openspool unprotect` | yes | `tag` |
| `openprinttag read` | yes | `tag`, `data` (`meta`, `main`, `aux`), `unknown_fields`, `uuids` (`brand_uuid`, `material_uuid`, `package_uuid`, `instance_uuid`: from the tag or derived, else `null`), `uri` (first URI record or `null`), `regions` (`meta`, `main`, `aux`: `offset`, `size` (`null`: overlaps another region or lies outside the data, not writable), `used`), `protection` (`none`, `password`, `lock` or `null`) |
| `openprinttag write` | yes | `tag`, `initialized` (`true`: the tag was set up anew), `blocks_written`, `protection`, `warnings`. Needs `--data` |
| `openprinttag unprotect` | yes | `tag`, `warnings` (e.g. privacy and destroy passwords that could not be changed). Removes the password protection of an ICODE SLIX2 |
| `tigertag read` | yes | `tag`, `signature` (`valid`: certified TigerTag+ of a manufacturer, `none`, `invalid`: not made for this tag), `data` (see [below](#tigertag-data)) |
| `tigertag write` | yes | `tag`, `data` (as written), `warnings`. Needs `--data`. Writes NTAG213, NTAG215 and NTAG216 without a password; the tag is never signed |
| `tigertag products` | no | `brand`, `products` (each like `data`, without what only a tag has: `date` and `message` are `null`). Needs `--brand` |
| `tigertag lists` | no | `materials`, `aspects` (names), `brands`: `name`, `products` (number) |
| `database status` | no | `databases`: `name` (`tigertag`), `date` (of the data, `null`: not there), `products` |
| `database update <name>` | no | `name`, `date`, `products`, `changed` (`false`: it was up to date). Loads what changed from the [source](../THIRD_PARTY_NOTICES.md); on an error the old data stays |
| `bambu read` | yes | `tag`, `dump`: `uid`, `material`, `filament_name`, `variant_id`, `color_rgba`, `production_date`, `blocks` (64); `stored` (`not_saved`, `saved`, `already_stored`, `differs`, `save_failed`); `file` (of a new scan) |
| `bambu clone` | yes | `dump_uid`, `tag` (as found before writing), `method` (`cuid`, `fuid`, `ufuid`, `gen4`), `verified`, `ams` (`safe`, `writable`, `no_result`, `skipped`, `not_checked`) |
| `bambu keys` | no | `uid`, `keys_a` (16) |
| `spoolman check` | no | `server`, `version`, `tags_supported`, `minimum_version` |
| `spoolman list` | no | `spools`: `id`, `filament` (`id`, `name`, `vendor`, `material`, `color_hex`; several colors separated by commas), `remaining_weight`, `archived`, `tags` |
| `spoolman link` | without `--uid` | `uid`, `spool_id`, `moved_from` (`spool_id` or `filament_id`, or `null`) |
| `spoolman unlink` | no | `spool_id`, `unlinked` |
| `spoolman find` | without `--uid` | `uid`, `spool` (as in `spoolman list`) or `null`, `filament` (as there, with `tags`) or `null`; exit code 0 also without a link |
| `spoolman send` | yes | `server`, `user` (`null`: none), `password_sent`. Saves the Spoolman server and login on the LCDWIKI ES3C40P, with its microSD card inserted, and replaces those saved there; asks the server nothing. Confirm it on the screen of the board within 60 seconds |
| `firmware check` | yes | `board`, `reader_firmware`, `reader_protocol`, `shipped_firmware`, `shipped_protocol` (`null`: none shipped), `update_available` (`false` if the reader reports no firmware version); with `--release` or `--url` also `web_firmware` (`null`: the file has no description), `web_bytes` |
| `firmware flash` | see below | `board`, `file`, `shipped_firmware` (`null`: own file), `port`, `reader_firmware`, `verified`; with `--release` or `--url` only `web_firmware` (as above), `reader_firmware`, `verified` |
| `wifi search` | no | `readers`: `port` (for `--port`), `name`, `address`, `mcu`, `board`, `firmware`, `protocol` (`null`: not told), `protected`. Takes about 4 s |
| `wifi status` | yes | `ssid` (`null`: no network), `name`, `address` (`null`: not connected now), `protected` (has an access password) |
| `wifi join` | over USB | as `wifi status`. The reader keeps the network and its password, readable for anyone who has the board; stored only if it could be joined |
| `wifi forget` | over USB | –. Removes the access password, too |
| `wifi protect` | over USB | as `wifi status`. Sets the access password for programs in the network, 8 to 63 bytes; needs `--reader-password-stdin` |
| `wifi unprotect` | over USB | as `wifi status`. Removes it |
| `passwords list` | no | `passwords` (names only), `persistent` |
| `passwords add <name>` | no | `name`. Reads the password from stdin like `--password-stdin`; `FFFFFFFF` is refused |
| `passwords remove <name>` | no | `name` |
| `passwords export <file>` | no | `file`, `count`; never overwrites a file |
| `passwords import <file>` | no | `added`, `renamed` |
| `passwords send` | yes | `count` (sent), `added`, `renamed`. Saves passwords on the LCDWIKI ES3C40P, with the UIDs of their tags; needs `--password` or `--all`; with `--all` one name the board cannot store (longer than 64 bytes or with control characters) ends it with `invalid_argument`, nothing is sent. Confirm it on the screen of the board within 60 seconds |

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

`tag clone` needs both tags one after the other: when it logs "swap the
tags" on stderr, take the source away and place the target. It waits up to
60 s for that, or as long as `--wait` says; without a new tag it ends with
`no_tag`. It overwrites a target that holds data, if every sector or block
can be written, and refuses it otherwise. Started again with the same two
tags it writes only what is missing.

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

Ctrl+C or `SIGTERM` while `firmware flash` writes cancels it and still prints the result, code `cancelled`. A reader that
takes the firmware itself, over USB or Wi-Fi, keeps the one before; a flash tool may leave the board without working
firmware. When a reader that takes the firmware itself has the last byte, it is too late to cancel: the firmware is
installed. The reader gives up an upload over USB after 10 seconds.

Once a command that writes, resets or clones a tag has sent its first write, Ctrl+C or `SIGTERM` lets the running step
end, sends no further one and still prints the result: a code for a partly written tag ([below](#codes-and-exit-codes)),
or `ok` if everything was written already. `classic scan` and `reader send` send a single command and end at once.

After such a result the program ends by the signal on Linux and macOS (130 or 143 in a shell), on Windows with the
exit code of the result. A second Ctrl+C or `SIGTERM` ends it at once, as the first one does everywhere else.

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
{"cli":26,"command":"bambu keys","status":"ok","result":{"uid":"3A1C6DAE","keys_a":["…"]}}
{"cli":26,"command":"tag info","status":"error","code":"no_tag","message":"No tag on the reader."}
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

| Key | Value |
|-----|-------|
| `kind` | `tigertag` (own values), `tigertag+` (a product of the database) or `init` (prepared, no data yet; not for writing) |
| `product` | Product number of a TigerTag+, else `null`. With `--data` it fills in all other keys; those given win |
| `series`, `name`, `sku` | Of the product, from the database; `--data` ignores them |
| `type` | `filament`, `resin` or a number; only `filament` can be written |
| `material`, `brand`, `aspect`, `aspect2` | Names as in `tigertag lists` |
| `material_id`, `brand_id`, `aspect_id`, `aspect2_id` | Their numbers; in `--data` the number wins over the name |
| `colors` | One to three, `#RRGGBB`; two or three need an aspect such as `Bicolor` or `Tricolor` |
| `alpha` | Opacity, 0 to 255 |
| `weight`, `remaining` | g; without `remaining` the spool is full |
| `diameter` | 1.75 or 2.85 mm |
| `min_temp`, `max_temp`, `bed_min_temp`, `bed_max_temp`, `dry_temp` | °C |
| `dry_time` | h |
| `td` | HueForge transmission distance, 1 to 100 |
| `message` | Text of at most 28 bytes |
| `date` | UTC, e.g. `2026-01-02T03:04:05Z`; without it the time of writing |
| `tag_number`, `tag_count` | This tag and all tags of the spool, 1 to 15 |

`null`: not given. The keys from `diameter` to `td` are missing for anything
but filament. A new TigerTag needs at least `material`; without `brand` it is
`Generic`, without `diameter` 1.75 mm.

```json
{"product":3671725876,"message":"Shelf 3"}
{"material":"PLA","brand":"Prusament","aspect":"Matt","colors":["#112233"],"weight":1000,"min_temp":200,"max_temp":220}
```

## Codes and exit codes

| Exit code | Meaning | Codes |
|-----------|---------|-------|
| 0 | OK | |
| 1 | Failed | all others |
| 2 | Wrong call | `missing_argument`, `unknown_command`, `unknown_option`, `invalid_argument` |
| 3 | Refused, nothing written | `refused` (write check), `declined` (question not confirmed), `tag_mismatch` (another tag than `--uid`, or than checked), `password_needed` (password missing or wrong), `not_possible`, `not_protected`, `not_linked` (spool without tag), `not_accepted` (not confirmed on the screen of the board) |
| 4 | Reader | `connect_failed`, `login_needed` (access password missing or wrong), `not_identified`, `firmware_too_old`, `not_supported`, `no_reader` (no reader chip answers), `no_answer`, `unexpected_reply`, `busy` |

The same situation has the same code in every command. Failed (1):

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
- Spoolman and `database update`: `network`, `timeout`, `http`, `bad_reply`; Spoolman also `too_old`, `conflict`,
  `database update` also `save_failed`; `no_database`: the TigerTag data is missing;
- firmware: `no_esptool`, `no_flash_tool`, `no_firmware`, `flash_failed`,
  `version_mismatch`, `cancelled` (Ctrl+C); over Wi-Fi `wifi_failed`, `download_failed`,
  `update_refused` (no firmware there, not for this board, another version since the question, or it cannot be used); the firmware did not change;
- passwords: `no_keychain`, `no_passwords`, `password` (the keychain did not
  return, save or delete it; also `spoolman send`), `save_failed` (it could not be saved which password the tag
  gets; nothing written);
- `passwords send`, `spoolman send`: `no_storage` (the board could not save it, e.g. without its microSD card),
  `cancelled` (stopped before the answer);
- `failed`: anything else.

## Questions

Before risky steps the commands ask by a stable ID. In a terminal the
CLI asks; without one, or for the IDs marked *always*, only `--confirm <id>`
says yes. The question goes to stderr in every case, also when it is
confirmed. Without a yes nothing is written (exit code 3, code `declined`,
the message names the missing `--confirm`).

| ID | Command | Asks before | |
|----|---------|-------------|---|
| `lock-permanent` | `openspool write --protect lock`, `openprinttag write --protect lock` | locking the tag for good | always |
| `ntag-cc` | `openspool write`, `tag clone` | giving an NTAG its NDEF format (capability container, one-time programmable) | always |
| `protection-remove` | `openspool write --protect none`, `openprinttag write --protect none` | removing the password of the tag | |
| `magic-cuid` | `bambu clone` | writing a Gen 2/CUID tag (the AMS may ruin it); its data is erased first | |
| `magic-fuid` | `bambu clone`, `tag clone` | writing a FUID tag (UID once, for good); `bambu clone` erases its data first | always |
| `magic-ufuid` | `bambu clone` | writing and sealing a UFUID tag | always |
| `magic-overwrite` | `bambu clone` | overwriting a Gen 4 tag that is not empty | |
| `reset` | `tag reset` | resetting the tag | |
| `reset-unrecoverable` | `tag reset` | resetting a tag whose content may be lost for good | always |
| `plain-http` | `spoolman` commands except `spoolman send` | sending user name and password to an `http://` address | |
| `spoolman-move` | `spoolman link` | moving a tag that another spool or filament holds | |
| `spoolman-unlink` | `spoolman unlink` | unlinking all tags of the spool | |
| `firmware-flash` | `firmware flash` | replacing the firmware on the controller | |
| `password-remove` | `passwords remove` | deleting a saved password | |
| `password-send` | `passwords send` | sending saved passwords to the board, in clear text over USB | |
| `spoolman-send` | `spoolman send` | sending the Spoolman server and login to the board, the password in clear text over USB | |
| `reader-send` | `reader send` | sending a command that skips every check | always |
| `block-write` | `type5 write` | overwriting the block (shows old and new bytes) | |
| `openprinttag-overwrite` | `openprinttag write` | setting up a tag anew that holds other data or whose OpenPrintTag regions are too small or overlap (their fields stay, except with `--clear`) | |
| `openprinttag-replace` | `openprinttag write --clear` | replacing all OpenPrintTag data of the tag | |
| `tag-clone` | `tag clone` | overwriting the target (says whether the UID comes along) | |
| `tigertag-overwrite` | `tigertag write` | overwriting a tag that holds other data | |
| `openspool-overwrite` | `openspool write` | overwriting a tag that holds other data | |
| `sector-scan` | `classic scan` | trying keys on every sector and writing the first block of each back unchanged | |
| `tigertag-signed` | `tigertag write`, `openspool write`, `tag clone` | overwriting a certified TigerTag+: its signature is lost for good | always |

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

As in the app: settings, own scans, the dump collection and filament database
next to the program, the TigerTag data there or its newer update, the language setting and the environment variables
listed under [Tests](development.md#tests).
