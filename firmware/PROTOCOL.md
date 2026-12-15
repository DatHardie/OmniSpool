# Serial JSON protocol (OmniSpool)

Connection: USB serial, **115200 baud**, 8N1. Line-based: one line = one
JSON object, terminated by `\n` (CR optional). The same framing is used on
every future transport (Bluetooth LE UART, TCP).

The single source of truth for all names is
[`libraries/OmniSpoolProtocol/src/OmniSpoolProtocol.h`](libraries/OmniSpoolProtocol/src/OmniSpoolProtocol.h)
(`SP_CMD_*`, `SP_ST_*`, `SP_KEY_*`, `SP_ERR_*`, `SP_EV_*`, `SP_RF_*`,
`SP_ENC_*`). Neither the app nor the firmware may use raw string literals
anymore.

Current feature level: **protocol 15** (since firmware 29). Parts marked
*planned* are reserved and specified as drafts; no reader implements them
yet.

## Contents

- [Message format](#message-format)
- [Identification and capabilities](#identification-and-capabilities)
- [Errors](#errors)
- [Events](#events)
- [Commands](#commands)
- [Tag identification and raw access](#tag-identification-and-raw-access)
- [Device settings](#device-settings)
- [Planned commands](#planned-commands)
- [Versioning](#versioning)
- [Adding new commands](#adding-new-commands)

## Message format

### Requests (app → reader)

| Key | Type | Meaning |
|-----|------|---------|
| `cmd` | string | Command name, required |
| `id` | integer 1–2147483647 | Optional request number. Protocol 3 readers echo it in the reply and in events of this command; older readers ignore it |
| `reader` | integer | Index into `readers` (default 0). Send a value other than 0 only to readers that list more than one entry |
| `timeout` | integer, ms | How long to wait for a tag (default 10000, range 100–60000). Send only if `opts` contains `timeout` |
| `enc` | string | Encoding of bulk fields, see below. Send only values the reader lists in `enc` |

### Replies (reader → app)

Every request gets exactly one reply. Protocol 3 readers echo `cmd` and,
if the request had one, `id`. The reply status is:

- the command-specific status of the existing commands (`ntag`, `bambu`,
  `scan`, `bambukdf`, or `ok`), unchanged since protocol 2;
- `ok` for every command added from protocol 3 on;
- `error` for every failure (see [Errors](#errors)).

Unsolicited messages are `ready` (after boot) and `event` (only after
`subscribe`). No other unsolicited status will be added.

### Data types

- Numbers are integers only (signed 32 bit). 8-bit readers have no
  floating point in their JSON library.
- Booleans are `true`/`false`.
- Strings: keys, names and codes are lowercase ASCII. `message` texts are
  English. String values on 8-bit readers are limited to 255 characters,
  except bulk fields.
- Times are milliseconds; sizes are bytes; pages and blocks are numbers
  as defined by the tag.

### Binary data

- **Hex** is the default: even length, no separators, upper or lower case
  accepted. Readers should send upper case.
- Identifiers and short values are always hex: `uid`, `key`, `keys`,
  `pwd`, `newpwd`, `pack`, `cc`, `lock`, `atqa`, `sak`, `getver`, `ats`,
  `ver`.
- **Bulk fields** (`data`, `blocks` elements) may use base64 (RFC 4648,
  standard alphabet, with padding) if the reader lists `b64` in `enc`. The
  app then adds `"enc":"b64"` to the request; bulk fields of the request
  and the reply are base64, and the reply repeats `"enc":"b64"`. A reply
  without `enc` is hex.
- Never send base64 to a reader that does not list it: an older reader
  would read a base64 string such as `AAAA` as hex.

### Line length and flow

- The reader accepts request lines up to `maxline` characters (without
  `\n`). Protocol 2 readers accept 8192, firmware 17 and 18 2208 (the
  longest single command), firmware 19 300 (one MIFARE Classic 1K sector
  per `mfcwrite` with every optional key). A longer line is discarded up
  to the next `\n` and answered with error `line_too_long` (protocol 3).
- The app splits commands that do not fit into `maxline`: `mfcwrite` and
  `ntagwrite` into consecutive parts (sector trailers keep their place
  last), `mfcread` into parts of at most (`maxline` + 1) / 16 blocks, and
  `ntagread` into page ranges when the reader announces `page` and
  `count`. Only a command that would be valid as one is split, so an
  invalid one is never turned into valid parts. The caller still gets one
  reply.
- The app accepts reply lines up to 1 MiB.
- The app sends one command at a time and waits for its reply or its
  timeout. Exceptions are reserved: `cancel` (planned) and readers that
  announce `queue` greater than 1 (planned).
- Replies arriving after a timeout are recognized by their `id` and
  ignored. From protocol 3 on the app takes a reply without `id` only if it
  is `invalid_json` or `line_too_long` (the reader could not read the `id`).

## Identification and capabilities

`ready` (after boot) and the reply to `ping` carry the same fields:

```json
{"status":"ready","device":"OmniSpool-ESP8266","fw":19,"proto":7,
 "mcu":"ESP8266","cmds":["ping","subscribe","scan","ntagread","ntagwrite",
 "ntagprotect","ntagunprotect","ntaglock","select","mfcread","mfcwrite","raw",
 "field","mfcwprobe"],
 "readers":[{"chip":"MFRC522","ver":"92","rf":["14a"],"raw":["bits","nocrc"]}],
 "maxline":300,"enc":["hex"],"events":["progress"],
 "opts":["reader","timeout","block0","page","count"]}
```

(One line on the wire; wrapped here.)

| Key | Since | Meaning |
|-----|-------|---------|
| `device` | 1 | Free text naming firmware and platform |
| `fw` | 1 | Firmware version of this platform |
| `proto` | 1 | Feature level of the protocol (missing = 1) |
| `mcu` | 3 | Microcontroller, e.g. `ESP8266`, `ESP32-S3`, `RP2040`, `RP2350`, `ATMEGA328P` |
| `cmds` | 3 | All commands the reader understands, including `ping` |
| `readers` | 3 | One object per RF front end: `chip` (e.g. `MFRC522`, `PN532`, `PN5180`, `ST25R3916`), optional `ver` (chip version, hex), `rf` (air interfaces: `14a`, `14b`, `15693`, `felica`, `lf`), from protocol 4 optional `raw` (see below), from protocol 10 optional `bus` (`spi` or `i2c`). From protocol 10 the list is empty while no reader chip answers |
| `maxline` | 3 | Longest accepted request line |
| `enc` | 3 | Bulk encodings, always contains `hex` |
| `events` | 3 | Events the reader can send (may be empty) |
| `opts` | 3 | Optional request keys the reader understands beyond `id`: `reader`, `timeout`, from protocol 6 `block0`, from protocol 7 `page` and `count` (for `ntagread`), from protocol 8 `keys` (for `scan`), from protocol 9 `anytype` (for `mfcread`, `mfcwrite`), later more |
| `queue` | planned | Commands the reader accepts before replying (missing = 1) |

`readers[].raw` (protocol 4) says which frames the [`raw`](#raw-frames)
command can send on this front end: `bits` (last byte with 1–7 bits) and
`nocrc` (frames without CRC_A). A front end without `raw` sends only whole
bytes with CRC_A. Magic card probes and writes need both
([readers-and-controllers.md](../docs/research/readers-and-controllers.md#what-this-means-for-the-reader-protocol)).

The app decides what a reader can do from `cmds`, `readers[].rf`,
`readers[].raw`, `events`, `enc` and `opts`, not from the `proto` number. For a reader
without these lists (protocol 1 or 2) the app assumes the protocol 2
command set, one MFRC522 with `14a`, `maxline` 8192, `enc` `hex`, no
events and no `opts`, and suggests a firmware update.

## Errors

```json
{"status":"error","cmd":"ntagread","id":7,"code":"wrong_tag","type":"MIFARE_1K",
 "message":"Not an NTAG213/215/216 tag"}
```

- `message` (all protocol versions): human-readable English text, shown
  verbatim in the protocol log.
- `code` (protocol 3): stable, machine-readable. Codes are never renamed
  or redefined; new codes may be added. The app treats an unknown or
  missing code like a generic error and shows `message`.
- Optional detail keys: `type` and `uid` of the tag found, `page`, `block`
  or `s` (sector) where it failed.

| Code | Meaning |
|------|---------|
| `invalid_json` | Line is not a JSON object |
| `line_too_long` | Line longer than `maxline` |
| `unknown_command` | `cmd` missing or not known (also from protocol 1/2 readers, without code) |
| `invalid_argument` | A key has a wrong type, range or format |
| `missing_argument` | A required key is missing |
| `not_supported` | Known command or option, but not on this reader, front end or tag |
| `no_tag` | No tag found within the timeout |
| `wrong_tag` | Tag found, but the command needs another kind (`type` names it) |
| `tag_mismatch` | Another tag than the requested `uid` is on the reader |
| `tag_lost` | The tag left the field during the command |
| `auth_failed` | Password or key not accepted |
| `read_failed` | Reading failed |
| `write_failed` | Writing failed |
| `verify_failed` | Read-back after writing differs |
| `locked` | Tag or configuration is locked |
| `busy` | Reserved: reader cannot take the command now |
| `cancelled` | Reserved: stopped by `cancel` |
| `internal` | Firmware error |
| `no_reader` | Protocol 10: no reader chip answers at the configured pins |

## Events

Events are unsolicited messages with status `event`. A reader sends them
only after the app has subscribed, so an older app never receives one.
Subscriptions end with a reset of the reader; the app subscribes again
after every `ready`.

| Request | Reply |
|---------|-------|
| `{"cmd":"subscribe","events":["progress"]}` | `ok` + `events` = the events now active |

Names the reader does not know are left out of the reply, not an error.
An empty list ends all subscriptions.

| Event | Keys | Status |
|-------|------|--------|
| `progress` | `cmd`, `id` of the running command, `done`, `total` (steps, e.g. sectors) | firmware 11: `scan`, `bamburead`, `bambuwrite`; firmware 12: also `mfcread`, `mfcwrite` |
| `tag` | `present` (bool), `uid`, `type`, `reader` | planned |
| `button` | `button` (index), `pressed` (bool) | planned (ROADMAP: hardware buttons) |
| `log` | `text` | planned |

Events are never replies: they do not end the running command. The app
ignores events and keys it does not know.

## Commands

### General

| Command | Request | Reply |
|---------|---------|-------|
| Ping | `{"cmd":"ping"}` | `ok` + identification (see above) |
| Subscribe (3) | `{"cmd":"subscribe","events":[...]}` | `ok` + `events` |

### Diagnostics and Bambu Lab

| Command          | Request                                                    | Response status |
|------------------|------------------------------------------------------------|-----------------|
| Sector diagnostic | `{"cmd":"scan"}`, from protocol 8 also `"keys":"<hex>"`    | `scan` (+ `uid`, `type`, `sectors` = list of `{"s","key","slot","read","write"}`) |
| Bambu KDF test (up to protocol 6) | `{"cmd":"bambukdf","uid":"<hex>"}`  | `bambukdf` (+ `uid`, `keys` = 16 derived keys, no tag needed) |
| Read Bambu tag (up to protocol 6) | `{"cmd":"bamburead"}`               | `bambu` (+ `uid`, `blocks` = 64 × 32 hex chars) |
| Write Bambu clone (up to protocol 6) | `{"cmd":"bambuwrite","blocks":"<2048 hex>","keepuid":bool}` | `ok` (+ `uid`, `mode` = `clone` or `data`) or `error` |

`scan` checks every sector from 1 on with its built-in key list, each key
as key A and then as key B; after a failed authentication it selects the
tag again. It reads the first block of the sector and writes the same data
back to test writing. With `keys` (protocol 8, announced in `opts`) it
first tries the key given for that sector, as key A and then as key B, and
only then the built-in list. `keys` holds 12 hex characters per sector, in
order from sector 0 (sector 0 is not scanned), for 1 to 16 sectors; the
app sends the keys A it derives from the UID for Bambu Lab tags. Any other
value is refused with `invalid_argument` before the tag is touched.
`"read":false` next to a key: the key fits, but the access bits deny
reading with it (from firmware 31, before the key was missing). If the tag
leaves or another one answers, `scan` ends with `tag_lost` (from firmware
31). In replies of `bambukdf` (up to protocol 6), `keys` is a list of 16 keys.

`bambukdf` takes a UID of 2 to 16 bytes (4 to 32 hex digits) and answers
`invalid_argument` otherwise. Before firmware 16 a UID longer than 16 bytes
overflowed a buffer and could restart the reader; send at most 16 bytes to
older firmware.

Firmware 19 (protocol 7) no longer has `bambukdf`, `bamburead` and
`bambuwrite` (see [one-time exception](#compatibility-rule)). The app
derives the keys itself (HKDF-SHA256 from the UID), reads with `select`
and one `mfcread` per sector, and clones with `mfcwrite` and `block0`; to
its callers it answers with the same `bambukdf` and `bambu` replies and,
for a key that is not accepted, with the same `read_failed` text as
firmware 16.

`type` values: `NTAG213`, `NTAG215`, `NTAG216`, `MIFARE_MINI`,
`MIFARE_1K`, `MIFARE_4K`, `ULTRALIGHT_NTAG`, `UNKNOWN`. New values may be
added; existing ones keep their meaning. The app treats unknown values as
unknown tags.

### NTAG213/215/216 (OpenSpool)

| Command          | Request                                                    | Response status |
|------------------|------------------------------------------------------------|-----------------|
| Read NTAG        | `{"cmd":"ntagread"}`, from protocol 7 also `"page":<n>,"count":<n>` | `ntag` (see below) |
| Write pages      | `{"cmd":"ntagwrite","page":<n>,"data":"<hex>"}`            | `ok` (+ `uid`, `type`, `bytes`) |
| Set password     | `{"cmd":"ntagprotect","newpwd":"<8 hex>","pack":"<4 hex>","auth0":<n>}` | `ok` (+ `uid`, `type`) |
| Remove password  | `{"cmd":"ntagunprotect","pwd":"<8 hex>"}`                  | `ok` (+ `uid`, `type`) |
| Lock permanently | `{"cmd":"ntaglock","uid":"<hex>"}`                         | `ok` (+ `uid`, `type`) |

All NTAG commands also accept `pwd` (8 hex characters, authenticates with
PWD_AUTH before the command) and `uid` (aborts if another tag is on the
reader). `ntagunprotect` requires `pwd`, `ntaglock` requires `uid`.

The `ntag` response contains:

- `uid`, `type` (`NTAG213`, `NTAG215`, `NTAG216`, from the storage size in
  the GET_VERSION answer), `pages` (total page count). Firmware 12 and newer
  accept every vendor whose product type is NTAG (low nibble of byte 2 is
  4, NXP AN10833 Table 1); earlier firmware only NXP.
- `cc`: capability container (page 3) as 8 hex characters
- `lock`: static lock bytes (page 2, bytes 2–3) and dynamic lock bytes,
  10 hex characters
- `auth0`, `access`: configuration bytes (AUTH0 255 = no password)
- `data`: user memory from page 4 to the last user page as hex
- with `page` and `count` (protocol 7, announced in `opts`): `page`
  (echo) and `data` = `count` pages from `page` on. Both keys are needed
  together (`missing_argument`); `page` ≥ 4, the range must lie in the
  user memory, and `count` is 1 to (`maxline` + 1) / 4 (firmware 19: 75),
  else `invalid_argument`.
- Without a range, firmware 19 answers `not_supported` (with `uid` and
  `type`) when the user memory does not fit into (`maxline` + 1) bytes
  (NTAG215, NTAG216); the app then reads in ranges.

Behavior (NXP NTAG213/215/216 data sheet, Rev. 3.2):

- From firmware 30 a `uid` that is empty, `null` or not a string is
  `invalid_argument` in every `ntag*` and `mfc*` command (before, it
  counted as missing), and so is a `page`, `block` or `count` above 255.
- `ntagwrite` writes from `page` ≥ 3 (page 3 = CC) up to the last user page
  and verifies by reading back. CC bits are one-time programmable, so page 3
  is compared bit by bit (written bits must be set).
- `ntagprotect` writes PWD, PACK, CFG1 (PROT cleared: reading stays open)
  and finally CFG0 with AUTH0. It then reselects the tag and checks
  PWD_AUTH and PACK. The app uses `auth0` = 2, so pages from 2 on (lock
  bytes, CC, data, configuration) need the password for writing.
- `ntagunprotect` sets AUTH0 to 255; PWD and PACK stay on the tag.
- `ntaglock` makes the tag read-only for good: CC byte 3 = `0F`, dynamic
  lock bits, CFGLCK and the static lock bytes. It cannot be undone.

### MIFARE Classic (Bambu Lab)

`keepuid=false` writes a full clone including block 0 (UID) onto a blank
Magic-CUID Gen 2 card. `keepuid=true` writes only the data blocks and keeps
UID and sector trailers. On Bambu tags (originals and finished clones) this
always fails: their sector trailers carry the access bytes `87 87 87`, which
set every data block to "read A/B, write never". The app therefore only
sends `keepuid=false`. From protocol 6 the app writes clones onto Gen 2 and
FUID cards with [`mfcwrite`](#mfcwrite) instead (block 0 with `block0`,
then blocks 1–63), which reads every block back. Firmware 17 and 18 still
have `bambuwrite` for older apps; firmware 19 does not.

### Boot message

After boot the reader sends `ready` with the identification fields,
regardless of commands. Opening the serial port resets the board only on
some systems (not on Linux with the NodeMCU's CH340, measured). The app
therefore sends a `ping` 1.5 s after connecting unless `ready` arrived,
and treats the `ok` answer like `ready`.

## Tag identification and raw access

Added in protocol 4 (firmware 12). All replies are `ok` or `error`. The
firmware moves bytes; the app knows the formats, keys and magic card
sequences.

| Command | Request (besides `cmd`, `id`, `reader`) | Reply keys |
|---------|------------------------------------------|------------|
| `select` | – (option `timeout`) | `uid`, `atqa`, `sak`, `type`, optional `getver`, `ats`, `magic` |
| `mfcread` | `block`, `count`, `key`, optional `keyb`, `uid` | `uid`, `type`, `block`, `data` (bulk) |
| `mfcwrite` | `block`, `data` (bulk), `key`, optional `keyb`, `uid` | `uid`, `type`, `bytes` |
| `raw` | `data`, optional `bits`, `crc`, `wupa` (option `timeout`) | `data`, `bits`, `uid` (with `wupa`) |
| `field` | `on` | `on` |
| `mfcwprobe` (5) | `block`, `key`, optional `keyb`, `uid` | `uid`, `type`, `block`, `writable` |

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
- `magic`: features found by the probes below; an empty list means none
  was found. Missing `magic` means the front end did not probe (it cannot
  send the frames). The list is open: the app ignores unknown values.
- From protocol 11 a front end without `bits` and `nocrc` in
  `readers[].raw` (the PN532, from protocol 12 the CLRC663, from protocol
  13 the PN5180, from protocol 14 the PN7150 and PN7160, from protocol 15
  the ST25R3916) runs no probes: no `magic`, no `ats`.

Probes, in this order. Each starts with a field reset (field off 10 ms,
on 10 ms) and, except the backdoor probe, a new select. They follow
Proxmark3 `MifareCIdent()` (RfidResearchGroup/proxmark3 @b1dbc19a,
`armsrc/mifarecmd.c:3488-3712`) and its magic card notes
(`doc/magic_cards_notes.md`), with the changes noted.

| Value | Probe | Result |
|-------|-------|--------|
| `gen1a`, `gen1b` | `40` (7 bits), then `43`, both without CRC | `0A` to both: `gen1a`; to `40` only: `gen1b` |
| `uscuid` | after a `0A` to `40`: `E0 00`+CRC (read configuration) | more than 1 byte back |
| `gen4gtu` | `CF 00000000 CC`+CRC (version with the default password) | reply with valid CRC. Proxmark3 sends `C6`, which can change the configuration of some cards (`magic_cards_notes.md`, UMC section), so OmniSpool uses `CC` |
| `fuid` | RATS `E0 50`+CRC | UID `AA55C396` (write-once card, UID not written yet) |
| `gen2` | RATS `E0 50`+CRC | ATS is one of the known Gen 2 answers (`mifarecmd.c:3571-3599`) |
| `ntag21x` | SAK `00` only: `30 F0`+CRC (READ page F0h) | 16 data bytes back (a genuine NTAG21x has no page F0h) |
| `gen3` | MIFARE Classic only: `30 00`+CRC (READ block 0 without authentication) | 16 data bytes back |
| `gdm` | MIFARE Classic only: `80 00`+CRC (magic authentication) | 4-byte nonce back; the authentication is not completed |
| `gen2` | MIFARE Classic only, if not already found: authenticate block 0 with key A `FFFFFFFFFFFF`, else key B `FFFFFFFFFFFF`, then the first part of WRITE (`A0 00`) | ACK `0A`: `gen2`. The field is switched off at once, so no data is sent and nothing is written. Skipped if neither key works |

The probes never send a write command with data. Tested on a plain MIFARE
Classic 1K (firmware 12, 2026-12-04: no feature found, same answer twice);
**not tested** on magic cards or NTAG.

### mfcread

Reads `count` blocks from `block` on: 1–64, and at most (`maxline` + 1) /
16 (firmware 19: 18), because the reader keeps the data until the reply
(protocol 7). Every sector touched is
authenticated with `key` (12 hex digits) as key A, or as key B with
`"keyb":true`. `uid` aborts with `tag_mismatch` if another tag is on the
reader. The range must lie inside the tag (Mini 20, 1K 64, 4K 256
blocks).

With `"anytype":true` (protocol 9, announced in `opts`) the reader skips
the check that the tag is a MIFARE Classic (by its SAK). This reaches a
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
step the reader selects the tag again; from firmware 31 it compares the UID
and answers `tag_lost` with `block` if no or another tag answers (also in
`mfcwrite` and `mfcwprobe`; before, `auth_failed`, or the command went on
with the other tag).

### mfcwrite

Writes the blocks in `data` (32 hex digits per block, 1–64 blocks) from
`block` on, with the same authentication as `mfcread`. Per sector the
data blocks are written first and read back, then the sector trailer, if
it is in the range.

- Block 0 is refused (`invalid_argument`) unless the request has
  `"block0":true` (protocol 6, announced in `opts`). `block0` must be
  `true` or `false`; with another `block` it changes nothing.
- With `block0`, block 0 is written alone: `block` 0 and exactly one
  block, else `invalid_argument`. Before any tag access the firmware
  checks BCC0 (byte 4 = XOR of bytes 0–3) and refuses a wrong one with
  `invalid_argument` and `block` 0: a wrong BCC makes magic Gen 2 cards
  undetectable (Proxmark3 `hf mf wrbl`, `client/src/cmdhfmf.c`). The tag
  must have a 4-byte UID, else `wrong_tag`. Block 0 is written and read
  back like any block; a card with a read-only block 0 answers
  `write_failed`. The new UID applies from the next selection, so the
  next request needs the new `uid`.
- Protocol 9: with `block0` the firmware also checks, before any tag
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

Reply `ok` with `bytes`. Errors: `auth_failed`, `write_failed`,
`verify_failed` with `block`.

### mfcwprobe

Added in protocol 5 (firmware 14). Tests whether `block` accepts a write,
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
- From protocol 11 a front end without `bits` and `nocrc` in
  `readers[].raw` (the PN532, from protocol 12 the CLRC663, from protocol
  13 the PN5180, from protocol 14 the PN7150 and PN7160, from protocol 15
  the ST25R3916) lacks `mfcwprobe` in `cmds` and answers `not_supported`.

Errors: `wrong_tag`, `tag_mismatch`, `auth_failed` with `block`, and
`tag_lost` with `block` if the answer is neither ACK nor NAK. An error
never means "not writable".

### raw frames

Sends one ISO 14443-A frame and returns what came back. The RF field stays
on and the tag keeps its state for the next command, so the app can send
sequences (e.g. magic card backdoor writes).

- `data`: 1–62 bytes. `bits`: valid bits in the last byte, 1–7, or 0 for
  8 (default). `crc`: `true` appends CRC_A (default `false`); it needs
  `bits` 0, otherwise `invalid_argument`.
- `wupa`: `true` first sends HLTA, WUPA, anticollision and select; the
  reply then contains `uid`. Without a tag: `no_tag`.
- The reply `data` contains every received byte including a CRC_A, `bits`
  the valid bits of the last byte (0 = 8). No answer is not an error:
  `data` is empty. A 4-bit ACK is `"data":"0A","bits":4`.
- Wait time for the answer: `timeout` if sent, else 100 ms. The MFRC522
  firmware limits it to 1600 ms (16-bit timer at 25 µs).
- `bits` other than 0 or `crc` false on a front end without `bits` or
  `nocrc` in `readers[].raw`: `not_supported`.

### field

`{"cmd":"field","on":false}` switches the RF field off, `true` on (with
10 ms for the tag to power up). Switching off resets every tag in the
field. Commands that need a tag switch the field on themselves.

## Device settings

Protocol 10. A reader without `cfgget` and `cfgset` in `cmds` (firmware
22 and older, 8-bit AVR boards) uses its built-in pins.

| Command | Request | Reply |
|---------|---------|-------|
| `cfgget` | `name` | `ok` + `name`, `value` |
| `cfgset` | `name`, `value` (string) | `ok` + `name`, `value` as applied; `no_reader` if no chip answers |

Setting `reader`: chip, bus and pins of the reader chip, a comma-separated
string. The firmware applies it at once and forgets it on restart; the app
sends it after connecting when the reader found no chip or the user chose
other pins, and again after a `ready` in the same connection. On the
ESP8266 that `ready` follows the boot ROM's output (another baud rate)
without a line end; the app finds it there.

- `auto` (after boot): the board's SPI pins, then I²C at 0x28. From
  protocol 11 an MFRC522, then a PN532 on each bus (PN532 on I²C at
  0x24); from protocol 12 a CLRC663 first (I²C 0x2B to 0x28), its probe
  only reads; from protocol 15 an ST25R3916 last (I²C 0x50), its probe
  only reads.
- `mfrc522,spi[,ss=<gpio>][,rst=<gpio>]`
- `mfrc522,i2c[,sda=<gpio>,scl=<gpio>][,addr=<n>][,rst=<gpio>]`; without
  `sda` and `scl` the core's I²C pins; `addr` decimal, 8–119, default 40
  (0x28).
- From protocol 11: `pn532,spi[,ss=<gpio>][,rst=<gpio>]` and
  `pn532,i2c[,sda=<gpio>,scl=<gpio>][,addr=36][,rst=<gpio>]`; the PN532
  address is fixed (0x24), another `addr` is `invalid_argument`. `rst` is
  the RSTPD_N pin (default -1). Older firmware answers `pn532` with
  `invalid_argument`.
- From protocol 12: `clrc663,spi[,ss=<gpio>][,rst=<gpio>]` and
  `clrc663,i2c[,sda=<gpio>,scl=<gpio>][,addr=<n>][,rst=<gpio>]`; `addr`
  40–43 (0x28–0x2B), default 43; `rst` is the PDOWN pin (high = power
  down, default -1). `readers[].chip` is `CLRC663`, `MFRC630` or
  `MFRC631` (product ID in the chip's EEPROM). Older firmware answers
  `clrc663` with `invalid_argument`.
- From protocol 13: `pn5180,spi[,ss=<gpio>],busy=<gpio>[,rst=<gpio>]`;
  `busy` (the BUSY line) is required, `rst` drives RESET_N (default: the
  board's reset pin, -1 is `invalid_argument`); `busy` must differ from
  `ss` and `rst`. SPI only; `auto` never looks for a PN5180. `busy` with
  another chip is `invalid_argument`. `readers[].chip` is `PN5180`, `ver`
  the firmware version (major and minor digit, e.g. `41`). Older firmware
  answers `pn5180` with `invalid_argument`.
- From protocol 14, for the NCI chips PN7150, PN7160 and PN7161:
  `pn7150,i2c[,sda=<gpio>,scl=<gpio>][,addr=<n>],irq=<gpio>,rst=<gpio>`,
  the same with `pn7160`, and `pn7160,spi[,ss=<gpio>],irq=<gpio>,rst=<gpio>`
  for the SPI variants. `irq` (the IRQ line) and `rst` (the VEN pin) are
  required and must differ from each other and from the bus pins named;
  `addr` 40–43 (0x28–0x2B), default 40; `irq` with a chip that has no
  such line is `invalid_argument`. `auto` never looks for these chips.
  `readers[].chip` is `PN7150`, `PN7160` or `PN7161` as the chip reports
  itself, whichever of the two names was set; `ver` is the last byte of
  its firmware version. These chips add parity and CRC_A themselves:
  `readers[].raw` stays absent for good. Older firmware answers both
  names with `invalid_argument`.
- From protocol 15, for the ST25R3916 and ST25R3916B:
  `st25r3916,spi[,ss=<gpio>][,irq=<gpio>]` and
  `st25r3916,i2c[,sda=<gpio>,scl=<gpio>][,addr=80][,irq=<gpio>]`; the
  address is fixed (0x50), another `addr` is `invalid_argument`. The chip
  has no reset pin: `rst` other than -1 is `invalid_argument`. `irq` (the
  IRQ line) is optional and must differ from the bus pins named: with it
  the firmware waits on the line and answers `no_reader` when the line
  does not follow the chip, without it the firmware asks the chip over
  the bus. `readers[].chip` is `ST25R3916` or `ST25R3916B`, `ver` the
  chip's identity byte (`2A`, `31`). No `raw` abilities yet. Older
  firmware answers `st25r3916` with `invalid_argument`.
- `rst=-1`: no reset pin. Pins the board cannot use, a pin used twice,
  an I²C pin pair the chip cannot route (or any `sda`/`scl` where the core
  fixes them), a bus the board does not offer (toolhead boards with I²C
  only), unknown keys or `sda` without `scl`: `invalid_argument`.

`cfgget` returns the setting in the same form, `auto` while nothing was
found.

## Planned commands

Reserved names with draft request and reply shapes. They follow the
generic reader operations in
[docs/research/tag-formats.md](../docs/research/tag-formats.md#what-a-reader-must-be-able-to-do):
the firmware moves bytes, the app knows the formats and derives keys. A
draft may still change until the first reader lists the command in
`cmds`; from then on the rules of [Versioning](#versioning) apply. All
replies are `ok` or `error`.

| Command | Request (besides `cmd`, `id`, `reader`) | Reply keys |
|---------|------------------------------------------|------------|
| `cancel` | – | ends the running command with `cancelled` |
| `t2read` | `page`, `count`, optional `pwd`, `uid` | `page`, `data` (bulk) |
| `t2write` | `page`, `data` (bulk), optional `pwd`, `uid` | `bytes` |
| `i15inv` | optional `flags` | `tags` (list of UIDs) |
| `i15xfer` | `data` (bulk, request without CRC), optional `uid`, `flags` | `data` (bulk) |
| `selftest` | – | `chip`, `ver`, result in `ok`/`error` |

Reserved prefixes for further commands: `t2`, `mfc`, `i15`, `raw`, `cfg`,
`diag`. Names starting with `x_` are experimental and never appear in a
release.

## Versioning

- `fw`: firmware version of the respective platform, increment by 1 on every
  behavior change (the app shows it in the log).
- `SP_PROTOCOL_VERSION` (`proto`): feature level of the protocol. Increment
  it when commands, keys or status values are added. The app offers the
  firmware it ships when that has a higher `fw` than the reader, and asks
  right away if the reader reports an older protocol.

| Protocol | Changes |
|----------|---------|
| 1 | FTG1 `read`/`write`, `scan`, Bambu commands |
| 2 | removed `read`/`write` (last incompatible change, before the first release); NTAG commands |
| 3 | `id`/`cmd` echo, error `code`, capability fields, `subscribe` and events, `line_too_long`, `reader`/`timeout`/`enc` options |
| 4 | `select` (identification and magic card probes), `mfcread`, `mfcwrite`, `raw`, `field`; `readers[].raw` |
| 5 | `mfcwprobe`, key `writable` |
| 6 | `mfcwrite` option `block0` (announced in `opts`) |
| 7 | `ntagread` options `page` and `count` (in `opts`), reply key `page`; `maxline` 300; `bambukdf`, `bamburead`, `bambuwrite` removed (one-time exception) |
| 8 | `scan` option `keys` (in `opts`) |
| 9 | `mfcread`/`mfcwrite` option `anytype` (in `opts`); `mfcwrite` refuses a block 0 whose SAK is not MIFARE Classic or whose ATQA claims a longer UID |
| 10 | `cfgget`, `cfgset` (setting `reader`), `readers[].bus`, error `no_reader`; `readers` may be empty |
| 11 | chip `pn532` in the setting `reader` and in `auto`; a front end without `bits` and `nocrc` runs no magic card probes and has no `mfcwprobe` |
| 12 | chip `clrc663` in the setting `reader` and in `auto`; `readers[].chip` `CLRC663`, `MFRC630`, `MFRC631` |
| 13 | chip `pn5180` with key `busy` in the setting `reader`; `readers[].chip` `PN5180` |
| 14 | chips `pn7150` and `pn7160` with key `irq` in the setting `reader`; `readers[].chip` `PN7150`, `PN7160`, `PN7161` |
| 15 | chip `st25r3916` in the setting `reader` (key `irq` optional) and in `auto`; `readers[].chip` `ST25R3916`, `ST25R3916B` |

### Compatibility rule

The protocol may only change in ways that stay compatible in both
directions: an older app works with a newer firmware and a newer app with
an older firmware (it may then offer fewer functions).

- Allowed: new commands, new optional keys in requests and responses, new
  error codes, new event names, new values in open lists (`type`, `chip`,
  `mcu`, `rf`).
- Not allowed: removing or renaming commands, keys, status values, error
  codes or event names, changing their meaning, type or unit, making an
  optional key required, or giving an existing command a different
  response status.
- Both sides ignore unknown keys. The firmware answers unknown commands with
  `{"status":"error","code":"unknown_command","message":"Unknown command"}`;
  the app treats a missing new key as "not supported".
- An optional request key that changes what a command does is sent only
  to readers that announce it (`opts`, `enc`, more than one entry in
  `readers`). Older readers ignore unknown keys and would silently do
  something else.
- New unsolicited messages are always events and are sent only after
  `subscribe`.
- One-time exception, before the first release (protocol 7, firmware 19):
  to save RAM, firmware 19 drops `bambukdf`, `bamburead` and `bambuwrite`
  and accepts only 300 characters per line. Apps up to protocol 6 can no
  longer read or clone Bambu Lab tags with it and cannot send commands
  longer than 300 characters (large NTAG and MIFARE Classic writes). The
  rule above applies unchanged from the first release on.

What each combination does:

| | Reader protocol ≤ 2 | Reader protocol 3 | Reader protocol 4 | Reader protocol 5 | Reader protocol 6 | Reader protocol 7 | Reader protocol 8 | Reader protocol 9 | Reader protocol 10 | Reader protocol 11 | Reader protocol 12 | Reader protocol 13 | Reader protocol 14 | Reader protocol 15 |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| App protocol ≤ 2 | as before | works; extra keys are ignored, no events (never subscribed) | as with protocol 3 | as with protocol 3 | as with protocol 3 | Bambu commands missing, commands over 300 characters fail (one-time exception) | as with protocol 7 | as with protocol 8 | as with protocol 9; with no reader chip found, tag commands answer `no_reader` | as with protocol 10 | as with protocol 11 | as with protocol 12 | as with protocol 13 | as with protocol 14 |
| App protocol 3 | works with the protocol 2 command set; no events, no `id` matching, errors by `message` only; the app suggests a firmware update | full function | works; the new commands are not used | as with protocol 4 | as with protocol 4 | as app protocol ≤ 2 | as with protocol 7 | as with protocol 8 | as with protocol 9; no reader setting | as with protocol 10 | as with protocol 11 | as with protocol 12 | as with protocol 13 | as with protocol 14 |
| App protocol 4 | as app protocol 3 | works without the protocol 4 commands: OpenSpool on NTAG only, Bambu clone without magic card detection, no Spoolman tag reading, no tag info; the app suggests a firmware update | full function | works; `mfcwprobe` is not used | as with protocol 5 | as app protocol ≤ 2 | as with protocol 7 | as with protocol 8 | as with protocol 9; no reader setting | as with protocol 10 | as with protocol 11 | as with protocol 12 | as with protocol 13 | as with protocol 14 |
| App protocol 5 | as app protocol 3 | as app protocol 4 | works without the AMS check of Bambu clones; the app suggests a firmware update | full function | works; `block0` is not used | as app protocol ≤ 2 | as with protocol 7 | as with protocol 8 | as with protocol 9; no reader setting | as with protocol 10 | as with protocol 11 | as with protocol 12 | as with protocol 13 | as with protocol 14 |
| App protocol 6 | as app protocol 3 | as app protocol 4 | as app protocol 5 | works; Gen 2 and FUID clones with `bambuwrite`, without read-back; the app suggests a firmware update | full function | as app protocol ≤ 2 | as with protocol 7 | as with protocol 8 | as with protocol 9; no reader setting | as with protocol 10 | as with protocol 11 | as with protocol 12 | as with protocol 13 | as with protocol 14 |
| App protocol 7 | as app protocol 3 | as app protocol 4 | as app protocol 5 | as app protocol 6 | full function | full function; the app splits long commands and reads Bambu tags with `mfcread` | works; `keys` is not used, the sector scan of Bambu tags tries only the built-in keys | as with protocol 8 | as with protocol 9; no reader setting | as with protocol 10 | as with protocol 11 | as with protocol 12 | as with protocol 13 | as with protocol 14 |
| App protocol 8 | as app protocol 3 | as app protocol 4 | as app protocol 5 | as app protocol 6 | full function | works without `keys`: the sector scan of Bambu tags tries only the built-in keys; the app suggests a firmware update | full function | as with protocol 8 | as with protocol 9; no reader setting | as with protocol 10 | as with protocol 11 | as with protocol 12 | as with protocol 13 | as with protocol 14 |
| App protocol 9 | as app protocol 3 | as app protocol 4 | as app protocol 5 | as app protocol 6 | as app protocol 8 | as app protocol 8 | works without `anytype`: a magic card whose block 0 claims another type is not recognized or repaired; the app suggests a firmware update | full function | works without the reader setting: the reader finds its chip only at its default pins or on I²C at 0x28 | as with protocol 10 | as with protocol 11 | as with protocol 12 | as with protocol 13 | as with protocol 14 |
| App protocol 10 | as app protocol 3 | as app protocol 4 | as app protocol 5 | as app protocol 6 | as app protocol 8 | as app protocol 8 | as app protocol 9 | works; no reader setting (the reader uses its built-in pins); the app suggests a firmware update | full function | works; the reader setting names only the MFRC522 and replaces a PN532 that `auto` found; with a PN532 no magic card detection, a Bambu clone is written as on a Gen 2 card | as with protocol 11, also with a CLRC663 | as with protocol 12; the app cannot choose a PN5180 | as with protocol 13; the app cannot choose a PN7150 or PN7160 | as with protocol 14, also with an ST25R3916 |
| App protocol 11 | as app protocol 3 | as app protocol 4 | as app protocol 5 | as app protocol 6 | as app protocol 8 | as app protocol 8 | as app protocol 9 | as app protocol 10 | works without the PN532: the app sends no PN532 setting and asks for firmware 25 | full function | works; the app does not know the CLRC663: a changed pin sends an MFRC522 or PN532 setting that replaces a CLRC663 found by `auto`; no magic card detection with it | as with protocol 12; the app cannot choose a PN5180 | as with protocol 13; the app cannot choose a PN7150 or PN7160 | works; the app does not know the ST25R3916: a changed pin sends a setting for another chip that replaces an ST25R3916 found by `auto`; no magic card detection with it |
| App protocol 12 | as app protocol 3 | as app protocol 4 | as app protocol 5 | as app protocol 6 | as app protocol 8 | as app protocol 8 | as app protocol 9 | as app protocol 10 | as app protocol 11 | works without the CLRC663: the app sends no CLRC663 setting and asks for firmware 26 | full function | as with protocol 12; the app cannot choose a PN5180 | as with protocol 13; the app cannot choose a PN7150 or PN7160 | works; the app does not know the ST25R3916: a changed pin sends a setting for another chip that replaces an ST25R3916 found by `auto`; no magic card detection with it |
| App protocol 13 | as app protocol 3 | as app protocol 4 | as app protocol 5 | as app protocol 6 | as app protocol 8 | as app protocol 8 | as app protocol 9 | as app protocol 10 | as app protocol 11 | as app protocol 12 | works without the PN5180: the app sends no PN5180 setting and asks for firmware 27 | full function | as with protocol 13; the app cannot choose a PN7150 or PN7160 | works; the app does not know the ST25R3916: a changed pin sends a setting for another chip that replaces an ST25R3916 found by `auto`; no magic card detection with it |
| App protocol 14 | as app protocol 3 | as app protocol 4 | as app protocol 5 | as app protocol 6 | as app protocol 8 | as app protocol 8 | as app protocol 9 | as app protocol 10 | as app protocol 11 | as app protocol 12 | as app protocol 13 | works without the PN7150 and PN7160: the app sends no setting for them and asks for firmware 28 | full function | works; the app does not know the ST25R3916: a changed pin sends a setting for another chip that replaces an ST25R3916 found by `auto`; no magic card detection with it |
| App protocol 15 | as app protocol 3 | as app protocol 4 | as app protocol 5 | as app protocol 6 | as app protocol 8 | as app protocol 8 | as app protocol 9 | as app protocol 10 | as app protocol 11 | as app protocol 12 | as app protocol 13 | as app protocol 14 | works without the ST25R3916: the app sends no setting for it and asks for firmware 29 | full function |

## Adding new commands

1. Add a constant to `OmniSpoolProtocol.h` (`SP_CMD_*`, keys `SP_KEY_*`).
   Use a reserved name if one fits.
2. Document it in `PROTOCOL.md` (request, reply, error codes) and increase
   `SP_PROTOCOL_VERSION`.
3. Firmware: add a `handle*()` function, the dispatch in `handleRequest()`
   and the name in `cmds`. Reply with `ok` or `error`; `jEnd()` adds `cmd`
   and `id`.
4. App: check `ReaderInfo::supports()` before sending; the tab sends the
   command with `startAction()` and evaluates `actionFinished`.
