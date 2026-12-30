# Serial JSON protocol (OmniSpool)

Connection: USB serial, **115200 baud**, 8N1. Line-based: one line = one
JSON object, terminated by `\n` (CR optional). ESP boards take the same lines
[over TCP](#in-the-network).

The single source of truth for all names is
[`libraries/OmniSpoolProtocol/src/OmniSpoolProtocol.h`](libraries/OmniSpoolProtocol/src/OmniSpoolProtocol.h)
(`SP_CMD_*`, `SP_ST_*`, `SP_KEY_*`, `SP_ERR_*`, `SP_EV_*`, `SP_RF_*`,
`SP_RAW_*`, `SP_MAGIC_*`). Neither the app nor the firmware writes the
names of commands, keys or status values as string literals.

This document describes **protocol 24** (firmware 64).

## Contents

- [Message format](#message-format)
- [Identification and capabilities](#identification-and-capabilities)
- [Errors](#errors)
- [Events](#events)
- [Commands](#commands)
- [Tag identification and raw access](#tag-identification-and-raw-access)
- [ISO 15693 tags (NFC-V)](#iso-15693-tags-nfc-v)
- [Device settings](#device-settings)
- [Saved passwords](#saved-passwords)
- [Spoolman server](#spoolman-server)
- [Filament databases](#filament-databases)
- [Firmware update](#firmware-update)
- [In the network](#in-the-network)
- [Versioning](#versioning)
- [Adding new commands](#adding-new-commands)

## Message format

### Requests (app → reader)

- `cmd` (string): command name, required.
- `id` (integer, 1–2147483647): optional request number, echoed in the reply and in events of this
  command.
- `reader` (integer, default 0): index into `readers`, for tag commands and for `cfgget` and `cfgset`.
- `timeout` (integer, ms): how long to wait for a tag (default 10000, range 100–60000); for `raw` how
  long to wait for the answer.

Requests are JSON as in RFC 8259. Anything else the firmware happens to
accept may be refused later. `\u0000` in a string is `invalid_json`.

### Replies (reader → app)

Every request gets exactly one reply with `cmd` and, if the request had
one, `id`. Its status is `ok`, or `error` for every failure (see
[Errors](#errors)); only [`login`](#login) succeeds with `ready`. Of a `cmd`
longer than 15 bytes the reply carries only the beginning. The reply to
`invalid_json` and `line_too_long` has neither, nor `cmd` if the request had none.

Unsolicited messages are `ready` (after boot), `event` (only after
`subscribe`) and the first line of a [TCP connection](#connection). No other
unsolicited status will be added.

### Data types

- Numbers are integers only (signed 32 bit). 8-bit readers have no
  floating point in their JSON library.
- Booleans are `true`/`false`.
- Strings: keys, names and codes are lowercase ASCII. `message` texts are
  English.
- Times are milliseconds; sizes are bytes; pages and blocks are numbers
  as defined by the tag.

### Binary data

Always hex: even length, no separators, upper or lower case accepted.
Readers send upper case.

### Line length and flow

- The reader accepts request lines up to `maxline` characters (without
  `\n`). A longer line is discarded up to the next `\n` and answered with
  error `line_too_long`. ESP32 boards on their native USB port also answer
  when nothing follows for 500 ms (firmware 47); the rest is a new line.
- A reply carries at most `maxdata` bytes in `data`, in whole blocks or
  pages.
- The app splits commands that do not fit: `mfcwrite` and `ntagwrite` into
  consecutive parts (sector trailers keep their place last), `mfcread` and
  `ntagread` into ranges. The caller still gets one reply.
- Every part of a split write carries `end`, the last block or page of the
  whole write; the firmware refuses a part whose `end` lies outside the tag
  before it writes anything. `ntagwrite` sends its last part first, so a
  reader without `end` (8-bit AVR boards, firmware before 36) also refuses
  a too long write before it writes. An `mfcwrite` too long for the tag is
  written in part on such readers.
- The app accepts reply lines up to 1 MiB.
- The app sends one command at a time and waits for its reply or its
  timeout.
- `ready` during a command means that the reader restarted: the app ends the
  command, no reply will follow.
- Replies arriving after a timeout are recognized by their `id` and
  ignored. The app takes a reply without `id` only if it is `invalid_json`
  or `line_too_long` (the reader could not read the `id`).

## Identification and capabilities

`ready` (after boot, and for each connection in the network) and the reply to
`ping` carry the same fields:

```json
{"status":"ready","device":"OmniSpool-RP2040","fw":58,"proto":23,
 "mcu":"RP2040","cmds":["ping","subscribe","scan","ntagread","ntagwrite",
 "ntagprotect","ntagunprotect","ntaglock","select","mfcread","mfcwrite","raw",
 "field","mfcwprobe","cfgget","cfgset","i15inv","i15xfer"],
 "readers":[{"chip":"MFRC522","ver":"82","rf":["14a"],
 "raw":["crc","bits","nocrc"],"bus":"spi"}],
 "chips":["mfrc522","pn532","clrc663","pn5180","pn7150","pn7160","st25r3916"],
 "maxline":300,"maxdata":300,"events":["progress"]}
```

(One line on the wire; wrapped here.)

**Firmware and board**

- `device`: free text naming firmware and platform.
- `fw`: firmware version of this platform. The image of the LCDWIKI ES3C40P counts on its own.
- `proto`: feature level of the protocol.
- `mcu`: microcontroller, e.g. `ESP8266`, `ESP32-S3`, `RP2040`, `RP2350`, `ATMEGA328P`.
- `board`: ID of the board's image in `firmware/images`. Only builds that define a board ID send it; of
  the shipped images these are the LCDWIKI ES3C40P and the toolhead boards. The app then flashes such a
  reader only with this image. Missing: the app chooses the board by `mcu` and USB ID.
- `name`: name [in the network](#in-the-network). Boards with Wi-Fi only.
- `address`: IPv4 address in the network. Boards with Wi-Fi only.

**Reader chips**

- `readers`: one object per reader slot. The index is the request key `reader` and never shifts. A slot
  without a reader chip is `{}`, otherwise it has:
  - `chip`: e.g. `MFRC522`, `PN532`, `PN5180`, `ST25R3916`
  - `ver`: chip version, hex
  - `rf`: air interfaces (`14a`, `15693`)
  - `raw`: frames it can send, see below
  - `bus`: `spi` or `i2c`, not on 8-bit AVR boards
- `chips`: chips the setting [`reader`](#device-settings) accepts on this board. Missing without `cfgset`.

**Commands and limits**

- `cmds`: all commands this connection may use, including `ping`. A single front end may still refuse one
  with `not_supported`.
- `events`: events the reader can send (may be empty).
- `maxline`: longest accepted request line.
- `maxdata`: most data bytes in one reply.
- `opts`: reserved for optional request keys added later, as `<command>.<key>`. Missing while there are
  none.

`readers[].raw` says which frames the [`raw`](#raw-frames) command can send
on this front end: `crc` (whole bytes with CRC_A), `bits` (last byte with
1–7 bits) and `nocrc` (frames without CRC_A). Missing or empty: no raw
frames. Magic card probes, writes to UFUID cards and `mfcwprobe` need
`bits` and `nocrc`
([readers-and-controllers.md](../docs/research/readers-and-controllers.md#what-this-means-for-the-reader-protocol)).
Only the MFRC522, the CLRC663 and (from firmware 49 on) the PN532 have them so far.

The app decides what a reader can do from these lists, not from the
`proto` number. Firmware before 32 (protocol 15 and lower) was never
released; the app only recognizes it and offers the update.

## Errors

```json
{"status":"error","cmd":"ntagread","id":7,"code":"wrong_tag","type":"MIFARE_1K",
 "message":"Not an NTAG213/215/216 tag"}
```

- `message`: human-readable English text, shown in the protocol log; for
  `no_tag`, `several_tags`, `tag_lost` and a `write_failed` without details the
  app shows its own translated text.
- `code`: stable, machine-readable. Codes are never renamed or redefined;
  new codes may be added. The app treats an unknown code like a generic
  error and shows `message`.
- Optional detail keys: `type` and `uid` of the tag found, and where it
  failed: `block` (MIFARE Classic) or `page` (NTAG). For `ntagprotect` and
  `ntaglock` the page names the step. `tagcode`: see `tag_error`.

**Request**

- `invalid_json`: the line is not a JSON object.
- `line_too_long`: the line is longer than `maxline`.
- `unknown_command`: `cmd` is missing or not known.
- `invalid_argument`: a key has a wrong type, range or format. Checked before the wait for a tag where
  possible.
- `missing_argument`: a required key is missing or `null`. A `uid` that is `null` is `invalid_argument`.
- `not_supported`: known command or option, but not on this reader, front end or tag.

**Tag**

- `no_tag`: no tag found within the timeout.
- `several_tags`: several ISO 14443-A tags answer; none was used. Only one may lie on the reader. An NFC-V
  tag beside them can hide it: its noise looks the same, so the answer may be `no_tag`.
- `wrong_tag`: tag found, but the command needs another kind (`type` names the one found).
- `tag_mismatch`: another tag than the requested `uid` is on the reader.
- `tag_lost`: the tag left the field during the command, or another one took its place.
- `auth_failed`: password or key not accepted.
- `read_failed`: reading failed.
- `write_failed`: writing failed.
- `verify_failed`: the read-back after writing differs.
- `locked`: tag or configuration is locked.
- `tag_error`: the tag itself refused the request of `i15xfer`. `tagcode` is its error code as 2 hex
  digits, missing if it sent none.

**Reader**

- `no_reader`: no reader chip answers at the configured pins, or it stopped answering while in use
  (firmware 46, not on 8-bit AVR boards).
- `busy`: the screen of the device, or an app on the other connection (USB or network), uses the reader.
  Nothing was done, try again later.
  - Only tag commands, `cfgset`, `pwdsave`, `spoolsave`, `datasave`, `fwupdate`, `fwload`, `fwcheck`, `wifiset`
    and `wifipwd` answer it.
  - The other one gets the reader no earlier than 3 seconds after the last of these commands.
  - `datasave`: also while the device loads databases from the internet.
  - As first line of a TCP connection: another app is connected.
- `cancelled`: the app withdrew `pwdsave`, `spoolsave`, `wifiset`, `fwcheck` or `fwload`.
- `internal`: firmware error.

**Saving on the device**

- `not_accepted`: the user declined `pwdsave` or `spoolsave` on the screen, or did not answer in time.
- `no_storage`: the reason depends on the command.
  - `pwdsave`, `spoolsave`: the device cannot save it (no card, another card, no room). `message` says why.
  - `dataget`, `datasave`: no microSD card, or not readable. `message` says why.
  - `fwupdate`: no room for a second firmware.
  - `wifipwd`: the flash memory did not take it.
  - As first line of a TCP connection: the access password cannot be read, set it again over USB.

**Network and firmware from the web**

- `wifi_failed`: the network cannot be joined. `message` says why.
- `login_needed`: the reader has an access password; only `login` is possible ([login](#login)).
- `download_failed`: the address cannot be reached, its server answers with an error, or the download
  broke off. `message` says why; the firmware did not change.
- `update_refused`: no firmware at the address, another version than `fw`, or the file is for another
  board, damaged, too large, not usable or could not be written. `message` says why; the firmware did not
  change.

## Events

Events are unsolicited messages with status `event`. A reader sends them
only after a subscription. It applies to the whole device and ends with a
reset of the reader; the app subscribes again after every `ready`.

`{"cmd":"subscribe","events":["progress"]}` is answered with `ok` and `events`, the events now active.

Names the reader does not know are left out of the reply, not an error.
An empty list ends all subscriptions.

The event `progress` comes during `scan`, `mfcread`, `mfcwrite` and `fwload`. Its keys:

- `cmd`, `id`: those of the running command.
- `done`, `total`: steps, e.g. sectors; for `fwload` bytes.

Events are never replies: they do not end the running command. The app
ignores events and keys it does not know.

## Commands

Commands that write to a tag need its `uid` (hex, from `select`) and answer
`tag_mismatch` without writing if another tag is on the reader: `scan`,
`mfcwrite`, `ntagwrite`, `ntagprotect`, `ntagunprotect`, `ntaglock` and
`i15xfer` (except for requests that only read). All other tag commands
except `select`, `raw`, `field` and `i15inv` accept `uid` in the same way.
Case does not matter; 4, 7 or 10 bytes, for `i15xfer` 8, everything else
is `invalid_argument`.

`type` in replies is the tag class from the SAK (NXP AN10833 Table 6):
`MIFARE_MINI`, `MIFARE_1K`, `MIFARE_4K`, `ULTRALIGHT_NTAG`, `UNKNOWN`. New
values may be added; the app treats unknown values as unknown tags.

### General

| Command | Request | Reply |
|---------|---------|-------|
| Ping | `{"cmd":"ping"}` | `ok` + identification (see above) |
| Subscribe | `{"cmd":"subscribe","events":[...]}` | `ok` + `events` |

### Sector scan

`scan` needs `uid` and takes optional `keys`. The reply has `uid`, `type` and `sectors`, a list of
`{"s","key","slot","read","write"}`.

`scan` checks every sector of a MIFARE Classic tag from 1 on with its
built-in key list, each key as key A and then as key B; after a failed
authentication it selects the tag again. **It writes:** it reads the first
block of the sector and writes the same data back, because only a complete
write proves that the sector is writable. A disturbed answer to the read is
asked for again up to five times (firmware 58, not on 8-bit AVR boards); the
write is sent at most twice.

With `keys` it first tries the key given for that sector, as key A and
then as key B, and only then the built-in list. `keys` holds 12 hex
characters per sector, in order from sector 0 (sector 0 is not scanned),
for 1 to 16 sectors; the app sends the keys A it derives from the UID for
Bambu Lab tags.

`s` is the sector, `slot` `A`, `B` or `-`, and `key` is `-` if no key fits.
`"read":false` next to a key: the key fits, but the access bits deny
reading with it.

### NTAG213/215/216 (OpenSpool)

| Command | Required keys | Optional keys |
|---------|---------------|---------------|
| `ntagread` | – | `page`, `count`, `pwd`, `uid` |
| `ntagwrite` | `uid`, `page`, `data` | `end`, `pwd` |
| `ntagprotect` | `uid`, `newpwd`, `pack`, `auth0` | `pwd` |
| `ntagunprotect` | `uid`, `pwd` | – |
| `ntaglock` | `uid` | `pwd` |

- `newpwd` has 8 hex characters, `pack` 4; `auth0` is 0–255.
- Every reply has `uid`, `type` and `model`. `ntagwrite` adds `bytes`, `ntagread` more keys (below).

All of them accept `pwd` (8 hex characters, authenticates with PWD_AUTH
before the command); `ntagunprotect` requires it. Tags other than
NTAG213/215/216 are refused with `wrong_tag`.

Reply of `ntagread`:

- `uid`, `type` (`ULTRALIGHT_NTAG`), `model` (`NTAG213`, `NTAG215`,
  `NTAG216`, from the storage size in the GET_VERSION answer; every vendor
  whose product type is NTAG, low nibble of byte 2 is 4, NXP AN10833
  Table 1), `pages` (total page count).
- `cc`: capability container (page 3) as 8 hex characters
- `lock`: static lock bytes (page 2, bytes 2–3) and dynamic lock bytes,
  10 hex characters
- `auth0`, `access`: configuration bytes as numbers (AUTH0 255 = no
  password)
- `data`: user memory from page 4 to the last user page as hex. If that is
  more than `maxdata` bytes: `not_supported`.
- With `page` and `count`: `page` (echo) and `data` = `count` pages from
  `page` on. Both keys are needed together (`missing_argument`); `page` ≥
  4, the range must lie in the user memory and fit into `maxdata`, else
  `invalid_argument`.

Behavior (NXP NTAG213/215/216 data sheet, Rev. 3.2):

- `ntagwrite` writes from `page` ≥ 3 (page 3 = CC) up to the last user page
  and verifies by reading back. CC bits are one-time programmable, so page 3
  is compared bit by bit (written bits must be set). A page without a valid
  answer is written again (not on 8-bit AVR boards), in `ntaglock` once, else
  up to five times (firmware 57); two clear refusals end it (firmware 58).
- `pwd` is sent again after a lost answer (firmware 57, not on 8-bit AVR
  boards), except if the tag counts wrong passwords (AUTHLIM) or its
  configuration cannot be read: then `auth_failed` can be a disturbed answer.
- `end` (optional, not on 8-bit AVR boards): last page of a write the app
  split into parts. It must not be below the last page of this part
  (`invalid_argument`, "Invalid end"); beyond the last user page the part is
  refused with "Page range" before anything is written.
- `ntagprotect`, `ntagunprotect` and `ntaglock` switch the field off and on
  after writing the configuration, so the change applies at once. Some
  tags that are no NXP original apply a new AUTH0 only after power-up.
- `ntagprotect` sets AUTH0 to 255 first, so an interrupted write never locks
  the tag with a password nobody knows. Then it writes PWD, PACK, CFG1 (PROT
  cleared: reading stays open) and finally CFG0 with AUTH0. After the field reset it writes the
  unchanged first protected user page (AUTH0, at least 4) without the
  password; if the tag accepts that, the answer is `verify_failed`
  "Password protection has no effect". It then reselects the tag and checks
  PWD_AUTH and PACK. The app uses `auth0` = 2, so pages from 2 on (lock
  bytes, CC, data, configuration) need the password for writing.
- `ntagunprotect` sets AUTH0 to 255; PWD and PACK stay on the tag.
- `ntagprotect` and `ntagunprotect` answer `locked` when the configuration
  is locked for good (CFGLCK).
- `ntaglock` makes the tag read-only for good: CC byte 3 = `0F`, dynamic
  lock bits, CFGLCK and the static lock bytes, in this order. It cannot be
  undone. Sent again after it stopped half way, it finishes the lock; a
  CFGLCK that is set already is left out (firmware 54). Once the static lock
  bytes are set, as on a completely locked tag, the answer is `write_failed`
  with `page` 3; `ntagread` shows the state (`lock`, `access`).

### Boot message

After boot the reader sends `ready` with the identification fields,
regardless of commands. Opening the serial port resets the board only on
some systems (not on Linux with the NodeMCU's CH340, measured). The app
therefore sends a `ping` at once and another one 1.5 s after connecting
unless the answer or `ready` arrived, and treats the `ok` answer like
`ready`.

## Tag identification and raw access

The firmware moves bytes; the app knows the formats, keys and magic card
sequences (so do the screens of a display board, which send the same
commands). Bambu Lab tags have no command of their own: the app derives the
keys from the UID (HKDF-SHA256), reads them sector by sector with `mfcread`
and writes clones with `mfcwrite`.

Keys besides `cmd`, `id` and `reader`:

| Command | Required | Optional | Reply |
|---------|----------|----------|-------|
| `select` | – | `timeout` | [see below](#select) |
| `mfcread` | `block`, `count`, `key` | `keyb`, `uid`, `anytype` | `block`, `data` |
| `mfcwrite` | `uid`, `block`, `data`, `key` | `keyb`, `block0`, `anytype` | `bytes` |
| `mfcwprobe` | `block`, `key` | `keyb`, `uid`, `anytype` | `block`, `writable` |
| `raw` | `data` | `bits`, `crc`, `wupa` | `data`, `bits` |
| `field` | `on` | – | `on` |

- The replies to `select` and the three `mfc` commands also have `uid` and `type`.
- `raw` also takes the option `timeout`. With `wupa` its reply also has `uid`.
- `mfcwrite` also takes the option `end` ([below](#mfcwrite)).

### select

Waits for a tag (`timeout`, default 10000 ms), identifies it and probes
for magic card features.

```json
{"status":"ok","cmd":"select","id":3,"uid":"3A1C6DAE","atqa":"0004","sak":"08",
 "type":"MIFARE_1K","magic":["gen2"]}
```

- `atqa`: 4 hex digits, most significant byte first (as in NXP AN10833);
  `sak`: 2 hex digits; `type`: as for the other commands.
- `getver`: GET_VERSION answer (8 bytes) of tags with SAK `00`, if the tag
  answers.
- `ats`: answer to RATS without CRC, if the tag answers.
- `sig`: answer to READ_SIG (`3C 00`, NXP NTAG213/215/216 data sheet
  §8.9) of tags whose GET_VERSION says NTAG: 32 bytes, empty if the tag
  does not answer, missing if the reader could not receive the answer. The
  app checks it against the NXP key (AN11350). Not on 8-bit AVR boards.
- `magic`: features found by the probes below; an empty list means none
  was found. Missing `magic` means the front end did not probe (it cannot
  send the frames). The list is open: the app ignores unknown values.
- A front end without `bits` and `nocrc` in `readers[].raw` runs no
  probes: no `magic`, no `ats`.
- `tag_lost`: the tag was gone or another one came before every probe had
  run (firmware 57, not on 8-bit AVR boards); no reply names half a result.
- Afterwards the field has been reset; the tag is no longer selected.

Probes, in this order. Each starts with a field reset (field off 10 ms,
on 10 ms) and, except the backdoor probe, a new select. They follow
Proxmark3 `MifareCIdent()` (RfidResearchGroup/proxmark3 @b1dbc19a,
`armsrc/mifarecmd.c:3488-3712`) and its magic card notes
(`doc/magic_cards_notes.md`), with the changes noted.

| Value | Frame sent | Found if |
|-------|------------|----------|
| `gen1a` | `40`, then `43` | `0A` to both |
| `gen1b` | `40`, then `43` | `0A` to `40` only |
| `uscuid` | `E0 00`+CRC | more than 1 byte back |
| `gen4gtu` | `CF 00000000 CC`+CRC | reply with valid CRC |
| `fuid` | RATS `E0 50`+CRC | the UID is `AA55C396` |
| `gen2` | RATS `E0 50`+CRC | the ATS is a known Gen 2 answer |
| `ntag21x` | READ `30 F0`+CRC | 16 data bytes back |
| `gen3` | READ `30 00`+CRC | 16 data bytes back |
| `gdm` | `80 00`+CRC | 4-byte nonce back |
| `gen2` | WRITE `A0 00` | ACK `0A` |

- `gen1a`, `gen1b` (backdoor): `40` has 7 bits; both frames go out without CRC.
- `uscuid`: only after a `0A` to `40`. The frame reads the configuration.
- `gen4gtu`: asks for the version with the default password. Proxmark3 sends `C6`, which can change the
  configuration of some cards (`magic_cards_notes.md`, UMC section), so OmniSpool uses `CC`.
- `fuid`: a write-once card whose UID is not written yet.
- `gen2` by RATS: the known answers are those in `mifarecmd.c:3571-3599`.
- `ntag21x`: only with SAK `00`. The frame reads page F0h, which a genuine NTAG21x does not have.
- `gen3`: MIFARE Classic only. The frame reads block 0 without authentication.
- `gdm`: MIFARE Classic only. The frame is the magic authentication, which is not completed.
- `gen2` by WRITE: MIFARE Classic only, if not already found.
  - The reader first authenticates block 0 with key A `FFFFFFFFFFFF`, else key B `FFFFFFFFFFFF`. If neither
    works, the probe is skipped.
  - It sends only the first part of WRITE and switches the field off at once, so no data is sent and
    nothing is written.

The probes never send a write command with data. Tested on MIFARE
Classic 1K, Gen 2/CUID and NTAG clones; **not tested** on other magic cards
and on NTAGs from NXP ([test status](../docs/test-status.md)).

### mfcread

Reads `count` blocks from `block` on: 1–64, and at most `maxdata` / 16.
Every sector touched is authenticated with `key` (12 hex digits) as key A, or as key B with
`"keyb":true`. `uid` aborts with `tag_mismatch` if another tag is on the
reader. The range must lie inside the tag (Mini 20, 1K 64, 4K 256
blocks).

With `"anytype":true` the reader skips the check that the tag is a MIFARE Classic (by its SAK). This reaches a
magic Gen 2 card whose block 0 carries a SAK of another type: many of
these cards answer with the SAK and ATQA of block 0, so a wrong SAK hides
them from every MIFARE Classic command (Proxmark3
`doc/magic_cards_notes.md`, "MIFARE Classic DirectWrite aka Gen2 aka
CUID"). The block range follows the reported SAK (20 blocks for a SAK of
another type); `anytype` must be `true` or `false`, else
`invalid_argument` before any tag access.

```json
{"cmd":"mfcread","block":4,"count":4,"key":"D3F7D3F7D3F7"}
{"status":"ok","cmd":"mfcread","uid":"3A1C6DAE","type":"MIFARE_1K","block":4,"data":"<128 hex>"}
```

`data` has 32 hex digits per block. Sector trailers come back as the tag
sends them: key A always and key B when not readable are `00`. Errors:
`wrong_tag`, `auth_failed` and `read_failed` with `block`. After a failed
step the reader selects the tag again and answers `tag_lost` with `block` if
no or another tag answers (also in `mfcwrite` and `mfcwprobe`).

### mfcwrite

Writes the blocks in `data` (32 hex digits per block, 1–64 blocks) from
`block` on, with the same authentication as `mfcread`. Per sector the
data blocks are written first and read back, then the sector trailer, if
it is in the range. If the tag's answer to a write gets lost, the firmware
looks whether the block is stored, else writes it again (not on 8-bit AVR
boards), up to five times, at bad contact up to twenty times (firmware 59); a
refused one twice. The data of block 0 and of trailers that lock themselves
goes out twice at most. So a block that refuses the write but already holds
the same data counts as written.

- Block 0 is refused (`invalid_argument`) unless the request has
  `"block0":true`. `block0` must be `true` or `false`; with another `block`
  it changes nothing.
- With `block0`, block 0 is written alone: `block` 0 and exactly one
  block, else `invalid_argument`. Before any tag access the firmware
  checks BCC0 (byte 4 = XOR of bytes 0–3) and refuses a wrong one with
  `invalid_argument` and `block` 0: a wrong BCC makes magic Gen 2 cards
  undetectable (Proxmark3 `hf mf wrbl`, `client/src/cmdhfmf.c`). The tag
  must have a 4-byte UID, else `wrong_tag`. Block 0 is written and read
  back like any block; a card with a read-only block 0 answers
  `write_failed`. The new UID applies from the next selection, so the
  next request needs the new `uid`.
- With `block0` the firmware also checks, before any tag
  access, that byte 5 (SAK) is a MIFARE Classic SAK and that bits 7–6 of
  byte 6 (ATQA, UID size) are 0 (4-byte UID), and refuses other values
  with `invalid_argument` and `block` 0: such a block 0 makes these cards
  claim another type. `anytype` (see `mfcread`) lets `mfcwrite` write
  block 0 of a card that already claims another type, to repair it.
- Every sector trailer in `data` is checked before anything is written:
  the access bytes 6–8 must be consistent (inverted copies match, MIFARE
  Classic EV1 data sheet MF1S50YYX_V1 Rev. 3.2, §8.7.1). A format
  violation blocks the sector for good, so it is refused with
  `invalid_argument`.

```json
{"cmd":"mfcwrite","block":0,"key":"FFFFFFFFFFFF","uid":"11223344","block0":true,"data":"3A1C6DAEE50804006263646566676869"}
{"status":"ok","cmd":"mfcwrite","uid":"11223344","type":"MIFARE_1K","bytes":16}
```

`end` (optional, not on 8-bit AVR boards): last block of a write the app
split into parts. It must not be below the last block of this part
(`invalid_argument`, "Invalid end"); beyond the tag the part is refused
with "Block range outside the tag" before anything is written.

Reply `ok` with `bytes`. Errors: `auth_failed`, `write_failed`,
`verify_failed` with `block`.

### mfcwprobe

Tests whether `block` accepts a write,
without writing anything. The firmware authenticates `block` as `mfcread`
does, sends only the first part of the two-part MIFARE WRITE (`A0` and
the block address) and switches the RF field off before a data part could
follow. The tag answers the first part with a 4-bit ACK or NAK; it writes
only after the data part.

```json
{"cmd":"mfcwprobe","block":0,"key":"A1B2C3D4E5F6","uid":"3A1C6DAE"}
{"status":"ok","cmd":"mfcwprobe","uid":"3A1C6DAE","type":"MIFARE_1K","block":0,"writable":false}
```

- `writable`: `true` for ACK, `false` for NAK.
- Use: block 0 of a Bambu clone. If it accepts writes, the AMS overwrites
  it and the card no longer answers as a MIFARE Classic tag
  ([RFID Tag Guide issue #41](https://github.com/Bambu-Research-Group/RFID-Tag-Guide/issues/41)).
- Afterwards the field has been reset; the tag is no longer selected.
- A front end without `bits` and `nocrc` in `readers[].raw` answers
  `not_supported`.

Errors: `wrong_tag`, `tag_mismatch`, `auth_failed` with `block`, and
`tag_lost` with `block` if the answer is neither ACK nor NAK. An error
never means "not writable".

### raw frames

Sends one ISO 14443-A frame and returns what came back. The RF field stays
on and the tag keeps its state for the next command, so the app can send
sequences (e.g. magic card backdoor writes).

- `data`: 1–62 bytes, on a PN532 up to 25 with the CRC_A (before firmware 46:
  20), on a PN7150 or PN7160 up to 28 and on an ST25R3916 up to 40 (both only with `crc`), else `read_failed`. `bits`: valid bits in the last byte, 1–7, or 0 for
  8 (default). `crc`: `true` appends CRC_A (default `false`); it needs
  `bits` 0, otherwise `invalid_argument`.
- `wupa`: `true` first sends HLTA, WUPA, anticollision and select; the
  reply then contains `uid`. Without a tag: `no_tag`, with several: `several_tags`; `data` is not sent then.
  If none answers, the field goes off and on once and the search is repeated (firmware 56).
- The reply `data` contains every received byte including a CRC_A, `bits`
  the valid bits of the last byte (0 = 8). A PN532 receives up to 35 bytes;
  a longer answer is `read_failed`. No answer is not an error:
  `data` is empty. A 4-bit ACK is `"data":"0A","bits":4`.
- Wait time for the answer: `timeout` if sent (100 ms or more), else
  100 ms. The firmware limits it to 1600 ms (MFRC522: 16-bit timer at
  25 µs). A broken answer is `read_failed`.
- `bits` other than 0 or `crc` false on a front end without `bits` or
  `nocrc` in `readers[].raw`: `not_supported`.

### field

`{"cmd":"field","on":false}` switches the RF field off, `true` on (with
10 ms for the tag to power up). Switching off resets every tag in the
field. Commands that need a tag switch the field on themselves.

## ISO 15693 tags (NFC-V)

Only with a front end that lists `15693` in `readers[].rf` (so far the
PN5180, from firmware 34 the CLRC663 and from firmware 35 the PN7150,
PN7160 and PN7161); all others answer `not_supported`. Not on 8-bit AVR
boards.

Keys besides `cmd`, `id` and `reader`:

| Command | Required | Optional | Reply |
|---------|----------|----------|-------|
| `i15inv` | – | `timeout` | `tags` |
| `i15xfer` | `data`, `uid` | `flags`, `timeout` | `uid`, `data` |

`tags` is a list of `{"uid","dsfid"}`. Codes that only read also work without `uid` ([below](#i15xfer)).

UIDs are written as printed in data sheets, `E0` first; the firmware turns
them around for the air. Frames, flags and error codes: ISO/IEC 15693-3 as
in ST DS13519 Rev. 9, §7.4 and §7.6.

```json
{"cmd":"i15inv"}
{"status":"ok","cmd":"i15inv","tags":[{"uid":"E0040108662F6FBC","dsfid":"00"}]}
{"cmd":"i15xfer","uid":"E0040108662F6FBC","data":"2005","flags":64}
{"status":"ok","cmd":"i15xfer","uid":"E0040108662F6FBC","data":"0000000000"}
{"cmd":"i15xfer","uid":"E0040108662F6FBC","data":"2105CAFE0001"}
{"status":"error","cmd":"i15xfer","code":"tag_error","message":"The tag refused the request, error 0F","tagcode":"0F","uid":"E0040108662F6FBC"}
```

### i15inv

Waits for tags and lists up to 8 of them (`dsfid`: 2 hex digits). It asks
with one slot and a longer mask for every garbled answer, so it needs no
collision position from the reader chip. `no_tag` if none answers. With a
CLRC663 the field goes off and on afterwards; tags forget a password given.

### i15xfer

Sends one request to one tag and returns its answer.

- `data`: 1–53 bytes: the command code and its parameters, without flags,
  UID and CRC; from code `A0` on the manufacturer code follows the command
  code. Codes 00h, 01h (use `i15inv`) and 02h (no tag answers it) are
  `invalid_argument`.
- `uid` is required, except for the codes that only read: 20h, 23h, 2Bh,
  2Ch, 30h, 33h, 3Bh and 3Ch. Without it the first tag found is used. The
  request always goes out addressed to one UID.
- `flags`: 0 (default) or 64, the option bit 40h, e.g. for the lock status
  with each block; only for the codes that only read. High data rate and
  addressing are set by the firmware.
- The reply `data` is the answer without response flags and CRC, at most
  252 bytes; a longer answer is `read_failed`.
- The firmware looks for the tag first: `no_tag` and `tag_mismatch` (with
  the `uid` found) mean that the request was not sent.
- Without a valid answer it looks again: `tag_lost` if the tag is gone, else
  `read_failed`, or `write_failed` for all codes that do not only read. The
  tag may have changed then. Only reading is repeated (up to 6 times).

Except after `i15inv` with a CLRC663, the field stays on between these
commands, so a tag keeps its state (selected, password given). The next tag command for ISO 14443-A switches
the field off and back to that standard.

## Device settings

A reader without `cfgget` and `cfgset` in `cmds` (8-bit AVR boards) uses
its built-in pins.

| Command | Request keys | Reply keys |
|---------|--------------|------------|
| `cfgget` | `name` | `name`, `value` |
| `cfgset` | `name`, `value` | `name`, `value` |

`value` is a string. The reply to `cfgset` has the value as applied, or the error `no_reader` if no chip
answers.

Setting `reader`: chip, bus and pins of the reader chip, a comma-separated
string. The firmware applies it at once and forgets it on restart; the app
sends it after connecting when the reader found no chip or the user chose
other pins, and again after a `ready` in the same connection. On the
ESP8266 that `ready` follows the boot ROM's output (another baud rate)
without a line end; the app finds it there.

- A chip not listed in `chips`, or a bus the board does not offer
  (toolhead boards with I²C only), is `not_supported`.
- `auto` (after boot): the board's SPI pins, then I²C; boards whose I²C bus
  also serves other chips search I²C first. On each bus a
  CLRC663 (I²C 0x2B to 0x28), an MFRC522 (0x28), a PN532 (0x24) and an
  ST25R3916 (0x50), in this order.
- `mfrc522,spi[,ss=<gpio>][,rst=<gpio>]`
- `mfrc522,i2c[,sda=<gpio>,scl=<gpio>][,addr=<n>][,rst=<gpio>]`; without
  `sda` and `scl` the core's I²C pins; `addr` decimal, 8–119, default 40
  (0x28).
- `pn532,spi[,ss=<gpio>][,rst=<gpio>]` and
  `pn532,i2c[,sda=<gpio>,scl=<gpio>][,addr=36][,rst=<gpio>]`; the PN532
  address is fixed (0x24), another `addr` is `invalid_argument`. `rst` is
  the RSTPD_N pin (default -1).
- `clrc663,spi[,ss=<gpio>][,rst=<gpio>]` and
  `clrc663,i2c[,sda=<gpio>,scl=<gpio>][,addr=<n>][,rst=<gpio>]`; `addr`
  40–43 (0x28–0x2B), default 43; `rst` is the PDOWN pin (high = power
  down, default -1). `readers[].chip` is `CLRC663`, `MFRC630` or
  `MFRC631` (product ID in the chip's EEPROM).
- `pn5180,spi[,ss=<gpio>],busy=<gpio>[,rst=<gpio>]`;
  `busy` (the BUSY line) is required, `rst` drives RESET_N (default: the
  board's reset pin, -1 is `invalid_argument`); `busy` must differ from
  `ss` and `rst`. SPI only; `auto` never looks for a PN5180. `busy` with
  another chip is `invalid_argument`. `readers[].chip` is `PN5180`, `ver`
  the firmware version (major and minor digit, e.g. `41`).
- For the NCI chips PN7150, PN7160 and PN7161:
  `pn7150,i2c[,sda=<gpio>,scl=<gpio>][,addr=<n>],irq=<gpio>,rst=<gpio>`,
  the same with `pn7160`, and `pn7160,spi[,ss=<gpio>],irq=<gpio>,rst=<gpio>`
  for the SPI variants. `irq` (the IRQ line) and `rst` (the VEN pin) are
  required and must differ from each other and from the bus pins named;
  `addr` 40–43 (0x28–0x2B), default 40; `irq` with a chip that has no
  such line is `invalid_argument`. `auto` never looks for these chips.
  `readers[].chip` is `PN7150`, `PN7160` or `PN7161` as the chip reports
  itself, whichever of the two names was set; `ver` is the last byte of
  its firmware version. These chips add parity and CRC_A themselves:
  `bits` and `nocrc` stay missing in `readers[].raw` for good.
- For the ST25R3916 and ST25R3916B:
  `st25r3916,spi[,ss=<gpio>][,irq=<gpio>]` and
  `st25r3916,i2c[,sda=<gpio>,scl=<gpio>][,addr=80][,irq=<gpio>]`; the
  address is fixed (0x50), another `addr` is `invalid_argument`. The chip
  has no reset pin: `rst` other than -1 is `invalid_argument`. `irq` (the
  IRQ line) is optional and must differ from the bus pins named: with it
  the firmware waits on the line and answers `no_reader` when the line
  does not follow the chip, without it the firmware asks the chip over
  the bus. `readers[].chip` is `ST25R3916` or `ST25R3916B`, `ver` the
  chip's identity byte (`2A`, `31`).
- `rst=-1`: no reset pin. Pins the board cannot use, a pin named twice,
  an I²C pin pair the chip cannot route (or any `sda`/`scl` where the core
  fixes them), unknown keys or `sda` without `scl`: `invalid_argument`.
  Since firmware 37 also, in an `spi` setting, `ss`, `rst`, `busy` or
  `irq` on a pin of the board's SPI bus (SCK, MISO, MOSI): such a pin
  stops SPI. An `i2c` setting may use these pins; the next `spi` setting or
  `auto` sets up SPI again.
- Boards whose I²C bus also serves other chips (touch screen, audio codec)
  accept no other `sda` and `scl` than their own, no `ss`, `rst`, `busy` or
  `irq` on these two pins and no `addr` of those chips (LCDWIKI ES3C40P: 24
  and 56): `invalid_argument`. The bus stays on.

`cfgget` returns the setting in the same form, `auto` while `auto` found
nothing. After a failed `cfgset` the slot stays empty with the setting
sent last; tag commands answer `no_reader`.

## Saved passwords

Only boards that save tag passwords themselves list `pwdsave` in `cmds`.

`pwdsave` needs `name`, `pwd` (8 hex) and `pack` (4 hex); `uid`, `index` and `count` are optional. The reply
is `ok` with `index`, after the last line `ok` with `added` and `renamed`.

```json
{"cmd":"pwdsave","id":7,"index":0,"count":2,"name":"Shelf","pwd":"11223344","pack":"AABB","uid":"04A1B2C3D4E5F6"}
{"status":"ok","cmd":"pwdsave","id":7,"index":0}
{"cmd":"pwdsave","id":8,"index":1,"count":2,"timeout":60000,"name":"Box","pwd":"55667788","pack":"CCDD"}
{"status":"ok","cmd":"pwdsave","id":8,"added":2,"renamed":0}
```

- One line per password and tag, `count` lines in total (default 1, at most
  511), `index` from 0 (default 0). A password with several tags comes once
  per `uid`, with the same digits; without tags once without `uid`. Two
  passwords for the same `uid` are both tried on that tag.
- `name`: 1 to 64 bytes of UTF-8 without control characters and without
  white space at the start or end.
- After the last line the device asks on its screen and answers when the
  user has chosen; `timeout` is the time for all its questions together
  (without a key on the microSD card it asks a second one). Nothing is saved
  before.
- `index` 0 starts anew. Another gap or an invalid line is
  `invalid_argument`; then, and 10 seconds after a line, the device forgets
  the lines so far.
- Bytes from the app while the device asks withdraw the question
  (`cancelled`).
- A name that is taken by another password gets a number (`renamed`). A
  password the device has already, also under a number, is not saved twice.
- No command returns names or passwords. The lines are not encrypted: send
  them only over the cable.

## Spoolman server

Only boards that work with Spoolman themselves list `spoolsave` in `cmds`.

`spoolsave` needs `url`, the address of the server; `user` and `password` are optional. The reply is `ok`.

```json
{"cmd":"spoolsave","id":7,"timeout":60000,"url":"http://spoolman.local:7912","user":"hans","password":"…"}
{"status":"ok","cmd":"spoolsave","id":7}
```

- `url`: `http://` or `https://`, a name or IPv4 address, optional port and path, at most 200 bytes. No login,
  `?` or `#` in it, and not `localhost` or `127.…`, which the device cannot reach: `invalid_argument`.
- `user` at most 64 bytes, `password` at most 128; without `user` the password is ignored. The whole line must
  fit `maxline`.
- The device asks on its screen and answers when the user has chosen; `timeout` is the time for all its questions
  together, as for `pwdsave`. Nothing is saved before. Then the server and login replace the saved ones, also when
  no login was sent. The device does not connect to the server before it answers.
- Bytes from the app while the device asks withdraw the question (`cancelled`).
- No command returns server or login. The line is not encrypted: send it only over the cable.

## Filament databases

Only boards that keep databases on a microSD card list `dataget` and `datasave` in `cmds`.

```json
{"cmd":"dataget","id":7}
{"status":"ok","cmd":"dataget","id":7,"openspool":"2026-12-21T15:07:41Z","openprinttag":"","tigertag":"","bambu":""}
{"cmd":"datasave","id":8,"name":"originals/openspool.data","size":1349674,"packed":83606,"sha256":"5d0a…"}
{"status":"ok","cmd":"datasave","id":8,"offset":0,"maxline":4236}
{"cmd":"datasave","id":9,"offset":0,"data":"78DA…"}
{"status":"ok","cmd":"datasave","id":9,"offset":2048}
```

- `dataget` tells the date of each database, on the card or built in, empty if there is none. `unused`, if there, lists
  those of tag types that are not on the start screen, e.g. `["bambu"]`: send them only if the user asks for them.
- `datasave` sends one file. Each database has two, `name` is `originals/<key of dataget>.data` or
  `originals/<key of dataget>.index`. `.data` holds the files of the original project, `.index` where each of them is
  ([format](../docs/development.md#database-files)). Send `.index` right after its `.data`: until then the device
  cannot use that database.
- The first request has `size` (bytes) and `sha256` (64 hex) of the file, and `packed`, the size of its zlib
  stream (RFC 1950). `maxline` of the reply holds until this file ends.
- Then the zlib stream in order, at most 2048 bytes per request. `offset` of the reply is the block that comes
  next: a block with another `offset` is not written.
- After the last block the device checks the file, replaces the old one and answers. Until then the old one stays.
- `packed` 0 gives up. So does the device 10 seconds after the last request and when the TCP connection ends.
- `no_storage`, `write_failed` (the card is full or broken) and `verify_failed` (arrived damaged) end the file.
  After `invalid_argument` for a block it goes on.

## Firmware update

Boards that can take a new firmware while the old one runs list `fwupdate` in
`cmds`: ESP32 family and ESP8266, boards with a screen only in the network. No boot button is needed.

```json
{"cmd":"fwupdate","id":7,"size":448736,"md5":"0c1f…","baud":921600}
{"status":"ok","cmd":"fwupdate","id":7,"offset":0,"maxline":4236,"baud":921600}
{"cmd":"fwupdate","id":8,"offset":0,"data":"E907…","md5":"9b2a…"}
{"status":"ok","cmd":"fwupdate","id":8,"offset":2048}
```

- The first request has `size` (bytes), `md5` (32 hex) and optional `baud`
  (115200 to 921600). `maxline` of the reply holds for the update only. With
  `baud` in the reply both sides change to that speed after it; ports without a
  speed of their own (native USB, network) leave it out.
- Then the firmware in order, one block per request with the `md5` of its bytes; a block
  that arrived damaged is `invalid_argument` and not written. `offset` of the reply is the
  block that comes next: a block with another `offset` is not written.
- After the last block the reader checks everything, answers and restarts with the
  new firmware (`ready`).
- `size` 0 gives up. So does the reader 10 seconds after the last request and when the
  TCP connection ends. Then,
  and after an error that ends the update, the usual speed and `maxline` are back.
- What is sent: ESP32 family the app image (in the shipped files at 0x10000 up to and
  including its hash), ESP8266 the whole file.
- `no_storage`, `write_failed`, `verify_failed` (arrived damaged) and
  `not_supported` (firmware for another chip) end the update; the firmware before
  keeps running. After any other error the app sends the line again.
- ESP32 family: a new firmware that crashes or is reset before it has received a
  command or run for 10 seconds is dropped; the one before starts again. The
  ESP8266 has no way back, and no power failure may happen while its boot loader
  copies the new firmware after the restart.

### Over Wi-Fi

ESP8266 and ESP32 boards with Wi-Fi load a firmware from the web themselves, except boards with a
screen, where the user does it there. They need a [network](#in-the-network).

| Command | Optional keys | Reply keys |
|---------|---------------|------------|
| `fwcheck` | `url` | `size`, `fw` |
| `fwload` | `url`, `fw` | `size`, `fw` |

- `url`: a firmware file (http or https, ends with `.bin`, at most 200 bytes). Missing: the latest release.
- `fw` in the request: only this version, else `update_refused`.
- `size` is the size of the file in bytes, `fw` its version, missing if not told.
- When `fwload` replies, the board has loaded the firmware; it restarts with it after the reply (`ready`).
- Both take up to 30 s to join the network if it was lost, `fwcheck` then about 30 s more. `fwload` takes
  minutes and sends `progress`, `done` and `total` in bytes.
- Any line from the app, also an empty one, withdraws the running command
  (`cancelled`).
- The file is a complete image as in `firmware/images` or only the app, as for `fwupdate`. Any version is
  installed. A firmware that does not start is dropped as after `fwupdate` (ESP32 family).
- A file of the same name with `.json` instead of `.bin` may describe it: `mcu`, `fw`, `size` and `sha256`
  of the file, as in `firmware/images`; each may be missing. The board refuses an `mcu` that is not its own
  and a download that does not fit `size` or `sha256`. Only the first 1024 bytes of the description count.
- The server or the description must tell the size, else `update_refused`.
- Nothing is signed. An ESP32 checks the server's certificate of an https address, an ESP8266 does not.
- Up to 5 redirects are followed, to a complete address or to a path that starts with `/`, but not from
  https to http.

## In the network

ESP8266 and ESP32 boards with Wi-Fi stay in the stored network and take the same lines over TCP, port
7920. They try again by themselves when they lose it, at most 60 s apart.

| Command | Request keys | Reply |
|---------|--------------|-------|
| `wifiget` | – | `ssid`, `name`, `address`, `protected` |
| `wifiset` | `ssid`, `password` | as `wifiget` |
| `wifipwd` | `key`, `salt`, `rounds` | as `wifiget` |
| `login` | `proof` | status `ready` |

Request keys:

- `ssid`: 1 to 32 bytes. `""` forgets the network and the access password.
- `password` (optional): 8 to 63 characters. Missing: open network.
- `key` (64 hex), `salt` (32 hex), `rounds` (100000 to 5000000): the values for the access password, see
  [Login](#login). A `wifipwd` without `key` means: no access password.
- `proof`: 64 hex, see [Login](#login).

Reply keys:

- `ssid`: the stored network, `""` if there is none.
- `name`, `address`: name and IPv4 address. A missing `address` means not connected now.
- `protected`: whether the reader has an access password.
- `login` returns the keys of [`ready`](#identification-and-capabilities).

Behavior:

- `wifiset` stores a network only after it could join it, else the one before stays. Up to 30 s; any line
  from the app, also an empty one, withdraws it (`cancelled`). The password goes over the cable in clear text
  and stays readable in the flash memory for anyone who has the board; no command returns it.
- **Nothing is encrypted.** `wifiset`, `wifipwd`, `pwdsave` and `spoolsave` therefore work only over USB; in the network
  they are not in `cmds` and end with `not_supported`.
- Boards with a screen choose the network there: no `wifiset`, `fwcheck` and `fwload`.
- `name` (`omnispool-` and the last 6 digits of the MAC address) and, once in a network, `address` are also
  in `ready` and in the reply to `ping`, on every connection. Older firmware leaves them out.

### Finding a reader

The board answers DNS-SD ([RFC 6763](https://www.rfc-editor.org/rfc/rfc6763)) for `_omnispool._tcp.local`,
instance `name`. TXT: `mcu`, `board` (as in `ready`, may be missing), `fw`, `proto`, `pw` (`1`: has an access
password). Multicast ends at a router: an app should also keep the `address` it once got for a `name`, and
check the `name` in the first line.

### Connection

- The board sends the first line: `ready` or `login_needed`; or `busy` (another app is connected) or
  `no_storage` (its access password cannot be read), then it closes. All have `name`. There is one app at a
  time.
- USB works as well meanwhile. Who sends the first tag command has the reader (`busy`).
- When the connection ends, an update by `fwupdate` or a file by `datasave` is given up, and nothing waits for a
  tag any more; a command that already works on a tag ends first.

### Login

With an access password the first line is an error with what the app needs:

```json
{"status":"error","code":"login_needed","message":"This reader needs a password","salt":"9F0C…","rounds":600000,"nonce":"51AE…","name":"omnispool-1a2b3c"}
{"cmd":"login","id":1,"proof":"77D0…"}
```

- `key` = PBKDF2-HMAC-SHA256(password as UTF-8, `salt`, `rounds`, 32 bytes). The reader stores key, salt and
  rounds and never gets the password.
- `proof` = HMAC-SHA256(`key`, `"OmniSpool login"` followed by the 16 bytes of `nonce`).
- Until then every other command ends with `login_needed`. A wrong proof does too, with a new `nonce`, and
  the board reads the next line only 1 s later. After 15 s without a login the board closes the connection.
- The app must refuse `rounds` below 100000: a false reader could ask for a proof that is easy to crack.
- Whoever can read or change the traffic in the network can also take over a connection after the login.

## Versioning

- `fw`: firmware version of the respective platform, increment by 1 on every
  behavior change (the app shows it in the history). An image that sends
  `board` has its own count, above the general one.
- `SP_PROTOCOL_VERSION` (`proto`): feature level of the protocol. Increment
  it when commands, keys or status values are added. The app offers the
  firmware it ships when that has a higher `fw` than the reader, and asks
  right away if the reader reports an older protocol.

Changes per protocol level:

- **1–15**: development, never released.
- **16** (firmware 32): first level for a release.
- **17** (firmware 33): `i15inv`, `i15xfer`, error `tag_error`.
- **18** (firmware 36): `select`: `sig`; `ntagwrite`, `mfcwrite`: `end`. The NTAG configuration applies at
  once, and `ntagprotect` checks the protection.
- **19** (firmware 38): `ready`, `ping`: `board`.
- **20** (firmware 39): `pwdsave`, errors `not_accepted`, `no_storage`. `ntagprotect` turns the protection
  off first.
- **21** (firmware 41): error `several_tags`.
- **22** (firmware 42): TCP, and these new names:
  - Commands `fwupdate`, `wifiget`, `wifiset`, `wifipwd`, `login`, `fwcheck`, `fwload`
  - Errors `wifi_failed`, `download_failed`, `update_refused`, `login_needed`
  - `ready`, `ping`: `name`, `address`
- **23** (firmware 54, LCDWIKI ES3C40P 1042): `spoolsave`.
- **24** (firmware 64, LCDWIKI ES3C40P 1056): `dataget`, `datasave`.

### Compatibility rule

From the first release on, the protocol may only change in ways that stay
compatible in both directions: an older app works with a newer firmware and
a newer app with an older firmware (it may then offer fewer functions).

- Allowed: new commands, new optional keys in requests and responses, new
  error codes, new event names, new values in open lists (`type`, `chip`,
  `mcu`, `rf`, `board`).
- Not allowed: removing or renaming commands, keys, status values, error
  codes or event names, changing their meaning, type or unit, making an
  optional key required, or giving an existing command a different
  response status.
- A new command that writes to a tag requires `uid`.
- Both sides ignore unknown keys. The firmware answers unknown commands with
  `{"status":"error","code":"unknown_command","message":"Unknown command"}`;
  the app treats a missing new key as "not supported".
- An optional request key that changes what a command does is sent only
  to readers that announce it in `opts` as `<command>.<key>`. Older readers
  ignore unknown keys and would silently do something else.
- New unsolicited messages are always events and are sent only after
  `subscribe`.

## Adding new commands

1. Add a constant to `OmniSpoolProtocol.h` (`SP_CMD_*`, keys `SP_KEY_*`).
   Commands start with `t2` (every Type 2 tag), `ntag` (NTAG21x configuration), `mfc`, `i15`, `raw`,
   `cfg` or `diag` where one fits. Names starting with `x_` are experimental and never appear in a
   release.
2. Document it in `PROTOCOL.md` (request, reply, error codes) and increase
   `SP_PROTOCOL_VERSION`.
3. Firmware: add a `handle*()` function, the dispatch in `handleRequest()`
   and the name in `cmds` (`SUPPORTED_CMDS`). `handleRequest()` treats it as a
   tag command (`no_reader` without a reader chip, `busy` while another
   connection or the screens use the reader); one that needs no reader chip
   goes into `general`, and into `changes` too if it still needs that `busy`.
   One that works only over USB or only over Wi-Fi goes into
   `isAllowedHere()`. Reply with `ok` or `error`; `jEnd()` adds `cmd`
   and `id`. A command that writes checks `uid` first.
4. `OmniSpoolCore`: check `osc::ReaderInfo::supports()`, build the command
   and read the reply in a flow; app, `omnispool-cli` and display drive it
   ([layers](../docs/development.md#layers)). A page builds no command that
   writes.
