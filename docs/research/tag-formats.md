# Research: filament tag formats

Collected 2026-12-03 for the design of the reader protocol and of future
format support. Facts come from the cited sources (repository commit or
document version where available). **Nothing here was tested against real
tags or printers** unless stated otherwise. Update this file when a source
changes or a test confirms or refutes a statement.

Abbreviations: MFC = MIFARE Classic 1K; T2 = NFC Forum Type 2 tag
(NTAG/Ultralight); BE/LE = big/little endian; RE = reverse-engineered.

## Contents

- [What a reader must be able to do](#what-a-reader-must-be-able-to-do)
- [Overview](#overview)
- [Open formats](#open-formats): OpenSpool, OpenPrintTag, OpenTag3D,
  TigerTag, Eryone, SpoolEase, DFID
- [Printer vendor formats](#printer-vendor-formats): Bambu Lab, Snapmaker,
  Creality, Anycubic, QIDI, Elegoo, UltiMaker, MakerBot, XYZprinting,
  Dremel, Raise3D, Flashforge
- [Vendors without RF tags found](#vendors-without-rf-tags-found)
- [Resetting tags](#resetting-tags)
- [Secret keys](#secret-keys)
- [Open questions](#open-questions)
- [Sources](#sources)

## What a reader must be able to do

All formats below need only these generic reader operations. Key
derivation (HKDF, AES), signature checks and parsing can run in the app.

1. ISO 14443-A select, returning UID, ATQA and SAK.
   Needed by all 14443-A formats.
2. T2: read a page range, write pages.
   Needed by OpenSpool, OpenTag3D, TigerTag, Anycubic, Elegoo, Eryone, XYZprinting.
3. T2: raw page read without assuming an NDEF TLV.
   Needed by UltiMaker.
4. T2: PWD_AUTH (0x1B) with a password from the host.
   Needed by XYZprinting, Elegoo (if its guide is right).
5. MFC: authenticate a sector with key A or B from the host, read and write blocks.
   Needed by Bambu Lab, Snapmaker, Creality, QIDI.
6. ISO 15693: inventory plus raw addressed transceive, incl. NXP custom commands (IC manufacturer code 04h).
   Needed by OpenPrintTag, MakerBot.

Number of keys: Snapmaker 16 different keys, Creality one derived key plus
`FFFFFFFFFFFF`, Bambu Lab 16 UID-derived keys.

## Overview

**Open formats**

| Format | Tag | Protection | Specification |
|---|---|---|---|
| [OpenSpool](#openspool) | NTAG215/216 | none | official |
| [OpenPrintTag](#openprinttag) | ISO 15693, ICODE SLIX2 | optional | official, MIT |
| [OpenTag3D](#opentag3d) | NTAG215/216 | none | official, GPL-3.0 |
| [TigerTag](#tigertag) | NTAG213/215 | optional | official, CC-BY-4.0 |
| [Eryone](#eryone) | NTAG213 | none | official, no license |
| [SpoolEase](#spoolease) | NFC, type not verified | none | via OpenRFID |
| [DFID](#dfid-draft) | NTAG213/215, maybe MFC | CRC32 | draft, MIT |

- **Third-party tags**: yes for OpenSpool, OpenPrintTag, OpenTag3D and Eryone, for TigerTag unsigned. Not verified for
  SpoolEase, unknown for DFID.
- **Optional protection**: OpenPrintTag password or lock, TigerTag ECDSA signature, DFID RSA and encryption.

**Printer vendor formats**

| Format | Tag | Protection | Third-party tags |
|---|---|---|---|
| [Bambu Lab](#bambu-lab) | MFC (FM11RF08S) | UID-derived keys, RSA signature | genuine dumps only |
| [Snapmaker U1](#snapmaker-u1) | MFC | UID-derived keys, RSA signature | no |
| [Creality CFS](#creality-cfs) | MFC | AES-derived key, AES data | not verified |
| [Anycubic ACE Pro](#anycubic-ace-pro) | Ultralight C, NTAG21x | none | yes |
| [QIDI Box](#qidi-box) | MFC | default key | yes |
| [Elegoo CANVAS](#elegoo-canvas) | NTAG213 | none | yes |
| [UltiMaker](#ultimaker) | NTAG216 | CRC-8 only | community app |
| [MakerBot METHOD](#makerbot-method) | ISO 15693 | none seen | unknown |
| [XYZprinting](#xyzprinting) | NTAG213 | UID-derived password | no known way |

- **Anycubic, QIDI**: "yes" according to SimplyPrint.
- **Elegoo**: the official guide names a password.
- **[Dremel 3D45](#dremel-3d45)**: tag and protection unknown, only Dremel spools.
- **[Raise3D Pro3 HS](#raise3d-pro3-hs)**: tag, protection and third-party tags unknown.
- **[Flashforge AD5X / IFS](#flashforge-ad5x--ifs)**: no RFID found.

Where the vendor formats are described:

- By the vendor: Snapmaker U1 (source, GPL-3.0), QIDI Box (official wiki), Elegoo CANVAS (official guide + RE).
- RE without a license: Bambu Lab, Creality CFS, Anycubic ACE Pro.
- Other RE: UltiMaker (GPL-3.0 app), MakerBot METHOD (GPL-3.0 cloner), XYZprinting (forum).
- Dremel 3D45: FAQ only. Raise3D Pro3 HS: release notes only.

## Open formats

### OpenSpool

- **Tag:** ISO 14443-A, NTAG215/216 (documentation); NTAG213 marked
  unsupported.
- **Access:** none.
- **Data:** NDEF MIME `application/json`, JSON with string values.
- **Integrity:** none; anyone can write.
- **Source:** official (see below).
- **Reader needs:** T2 read/write + NDEF TLV.

What the known readers accept:

- The documentation lists NTAG215/216 only; NTAG213 is marked unsupported
  (spuder/OpenSpool @c060a06 `README.md:40`, `docs/rfid.md:30-32`).
- Field rules: `color_hex` 6 hex digits, `type` from Bambu Studio's
  `filament_type` list, `brand` from the Bambu profile list, otherwise
  treated as `Generic` (`docs/rfid.md`).
- OpenSpool ESPHome firmware:
  - requires `protocol`, `color_hex`, `type`, `min_temp`, `max_temp`,
    `brand` as string or number; extra fields are ignored;
  - when reading, ignores tags whose pretty-printed JSON exceeds 1024 bytes
    (lambda `pretty_json` in `firmware/conf.d/pn532_rfid-solo.yaml` and
    `pn532_rfid-ams.yaml`; ArduinoJson 7 indents with CRLF, two spaces per
    level and `": "`, `src/ArduinoJson/Json/PrettyJsonSerializer.hpp`);
    writing has no such limit;
  - when writing with alpha, stores an 8-digit `color_hex` itself
    (`pn532_rfid-solo.yaml:272`);
  - is built with the ESPHome 2025.8.1 built-in components
    (`.github/workflows/esphome.yaml:80,90`). In esphome/esphome @2025.8.1
    (4dc11f05) the reader:
    - treats a tag as MIFARE Classic only when its UID has 4 bytes
      (`nfc.cpp:15-21`, `pn532.cpp:358-366`);
    - starts at block 4 with key A `D3F7D3F7D3F7`, does not read the MAD or
      check the GPB, and expects the NDEF TLV at the start of block 4 with
      only NULL TLVs before it (`pn532_mifare_classic.cpp:11-63`,
      `nfc.cpp:23-50`);
    - formats blank tags like NXP AN1304: MAD `14 01 03 E1 …`, MAD trailer
      `A0A1A2A3A4A5 78 77 88 C1 FFFFFFFFFFFF`, NDEF trailers
      `D3F7D3F7D3F7 7F 07 88 40 FFFFFFFFFFFF` (`pn532_mifare_classic.cpp`,
      `format_mifare_classic_ndef_`).
  - ESPHome 2026.10.0 and newer (commit 6c501000, PR #19591) detect MIFARE
    Classic by SAK and also read tags with a 7-byte UID; OpenSpool gets this
    only when it is built with that ESPHome version. Not tested.
- Snapmaker U1 extended firmware
  (`overlays/firmware-extended/13-patch-rfid/root/home/lava/klipper/klippy/extras/filament_protocol_ndef.py:136-197`,
  `docs/design/openspool.md`):
  - NDEF/OpenSpool only on NTAG (`patches/02-add-ndef-protocol.patch:14`);
  - parses `color_hex` as one integer (8 digits give a wrong color);
  - parses `weight` with `int()` (fractions become 0) and `diameter` with
    `float()`;
  - reads the extra fields `subtype`, `alpha`, `additional_color_hexes`,
    `bed_min_temp`, `bed_max_temp`.
- OpenRFID: NDEF only on Ultralight/NTAG
  (`src/tag/ndef_tag_processor.py:63-69`); reads `brand`, `type`,
  `subtype`, `color_hex`, `alpha`, `diameter`, `weight`, `min_temp`,
  `max_temp` (`src/tag/openspool/processor.py:43-61`, checked 2026-12-10).
- Snapmaker U1: `subtype` is the material variant (Basic, Rapid, HF, Silk);
  the printer builds the profile name `<brand> <type> <subtype>`
  (`docs/design/openspool.md:58,66` @da9b098c). A full material name such
  as `TPU-95A` there would give a wrong profile name.
- No known reader uses a `material` field (checked 2026-12-10: OpenSpool
  `firmware/conf.d/pn532_rfid-solo.yaml` @c060a06, OpenRFID, Snapmaker U1).
  OmniSpool stores the SpoolmanDB material there; Spoolman's filament model
  has the same field (`spoolman/api/v1/models.py:226-229` @bdb92b17).

### OpenPrintTag

- **Tag:** ISO 15693 (NFC-V), designed for ICODE SLIX2 (80 × 4-byte blocks,
  79 for user data); any NFC-V tag allowed.
- **Access:** optional: SLIX2 PROTECT PAGE with a random per-package write
  password, or LOCK BLOCK; the aux region stays writable.
- **Data:** NDEF (Type 5 CC), MIME `application/vnd.openprinttag`, CBOR maps
  meta/main/aux.
- **Integrity:** no signature by design; anyone may write.
- **Source:** official, MIT.
- **Reader needs:** inventory, READ SINGLE/MULTIPLE BLOCKS, WRITE SINGLE
  BLOCK; SLIX2 custom commands for protection.

ICODE SLIX2 password handling (NXP SL2S2602 Rev 4.2):

- SET PASSWORD (B3h) sends the password XORed with the random number from
  GET RANDOM NUMBER (B2h), repeated twice (§9.5.3.1–9.5.3.2). Both commands
  must therefore run in one RF field session (inference).
- A wrong password makes the tag ignore every command until an RF reset
  (§9.5.3.2 remark).
- Further commands: WRITE PASSWORD B4h, PROTECT PAGE B6h, LOCK PAGE
  PROTECTION CONDITION B7h, READ SIGNATURE BDh.
- Password IDs: 01h read, 02h write, 04h privacy, 08h destroy, 10h EAS/AFI
  (Table 13).
- READ MULTIPLE BLOCKS past the end returns fewer blocks without an error
  (§9.6.3.1).
- OpenPrintTag derives `instance_uuid` from the 8-byte UID with `E0` as the
  first byte (`nfc_data_format.md:122-130`). ISO 15693 transmits the UID
  LSB first, so the reader protocol must define the byte order.

ICODE SLIX2 originality signature (checked 2026-12-19):

- READ SIGNATURE BDh returns 32 bytes, ECDSA on secp128r1 (§9.2.2,
  §9.5.3.20). The data sheet names no key and refers to an NXP application
  note that is not public.
- Key: Proxmark3 `originality.c` lists `048878A2…6E59F0` for "NXP ICODE DNA,
  ICODE 3, ICODE SLIX2", without an NXP reference. A valid signature shows
  an NXP ICODE chip; SLIX2 follows from the UID type bits.
- Message: the 8 UID bytes in air order (LSB first, `E0` last), no hash;
  r = bytes 0–15, s = bytes 16–31. The three samples in Proxmark3
  `recover_pk.py` verify this way and fail with the UID as printed (own
  check with the Python standard library).
- In addressed mode a genuine tag answers an unsupported command with error
  0Fh and stays silent only after a transmission error (§9.6.1, §9.6.2.2);
  OmniSpool therefore sends READ SIGNATURE up to three times.
- Feature flag bit 10 "ORIGINALITY SIG PP" (Table 74): READ SIGNATURE can be
  password protected; the data sheet does not say how. Not tested.

Checked for the implementation (2026-12-18; `main` still at 979482192cd3,
no releases):

- Only `material_class` is required (`data/main_fields.yaml:63-69`); 18
  fields are "recommended". Ranges exist only for `filament_diameter` and
  `min_nozzle_diameter`. Unknown keys must be kept on updates
  (`nfc_data_format.md` §3.1); an update writes only the changed region and
  never changes meta or the region layout (`nfc_technical_details.md` §3.2).
- The reference lays out an ICODE SLIX2 with 312 bytes and a 32-byte aux
  region (`tests/run_tests.py`); `tests/encode_decode/` has five vectors
  with the expected bytes. Its JSON form is `utils/schema/opt_json.schema.json`.
- `utils/opt_check.py:71-78` flags a lower value above an upper one
  (temperatures, weights, lengths, spool diameters) as an error; the writer
  `rec_update.py` writes such data all the same.
- The reference pins its Python packages in `requirements.txt` (cbor2 ~=5.7.1,
  numpy ~=2.2.3, ndeflib ~=0.3.3, last release of ndeflib 2019-05-27).
- SL2S2602 Rev 4.2: factory passwords 00000000 (read, write, EAS/AFI) and
  0F0F0F0F (privacy, destroy) (§9.2.3). PROTECT PAGE needs both the read and
  the write password (§9.5.3.6); with WL set and RL clear the lower page is
  write-protected by the write password only (Table 30). GET NXP SYSTEM
  INFORMATION (ABh) reports pointer, conditions, lock bits and features
  (§9.5.3.18, Table 71). PASSWORD PROTECT EAS/AFI (A6h) is permanent and uses
  the option bit to choose AFI (§9.5.3.16). The NXP write commands have the
  timing of WRITE SINGLE BLOCK ("write alike").
- `nfc_technical_details.md` §4.2.3 asks to mark the protection in byte 1 of
  the capability container. The bits are defined by the NFC Forum Type 5
  Tag specification, which is not freely available; ST DS13519 Rev 9 does
  not list them. OmniSpool leaves byte 1 at 40h.
- Length in byte 2 of the container (2026-12-23): OmniSpool reads that many
  8-byte units behind the container, cut at the end of the memory. The
  OpenPrintTag tools count the container in; both kinds of tag are readable
  this way. Not checked against the Type 5 Tag specification.
- Cross-check 2026-12-18: images of OmniSpool for ICODE SLIX2 (312 bytes),
  ST25DV04KC (512), ST25DV16KC (592, long NDEF record) and ICODE SLIX (112)
  decode alike with `rec_info.py --validate --opt-check` and are
  byte-identical to `nfc_initialize.py` + `rec_update.py` with the same data
  (packages as pinned in `requirements.txt`, Python 3.13).

### OpenTag3D

- **Tag:** ISO 14443-A T2, NTAG215/216 (≥ 504 bytes); version 2.000 dropped
  NTAG213 and SLIX2.
- **Access:** none; the spec says data "must remain unencrypted".
- **Data:** NDEF MIME `application/opentag3d`, binary BE memory map
  (spec.json v2.004).
- **Integrity:** none.
- **Source:** official, GPL-3.0.
- **Reader needs:** T2 read/write + NDEF TLV.

### TigerTag

- **Tag:** ISO 14443-A, NTAG213/215; pages 0x04–0x27 (144 bytes).
- **Access:** none; "never write-locked".
- **Data:** raw binary BE from page 4, not NDEF; 80 bytes data + 64 bytes
  signature.
- **Integrity:** optional ECDSA-P256 over SHA-256(7-byte UID ‖ page 4 ‖
  page 5); public key in the repository. Anyone can write unsigned tags;
  only TigerSystem signs.
- **Source:** official; spec CC-BY-4.0, code Apache-2.0, database CC0.
- **Reader needs:** T2 read of pages 0–0x27 (the UID is needed for the
  signature).

### Eryone

- **Tag:** NTAG213 suggested.
- **Access:** none.
- **Data:** NDEF URI
  `https://eryoneoffical.github.io/RFID_Web/?data=en~BRAND-MAT-SUB-RRGGBB-AA-min-max-bed-dia×100-grams-YYMM~`.
- **Integrity:** none; anyone can write.
- **Source:** official repository, no license.
- **Reader needs:** NDEF read.

### SpoolEase

- **Tag:** NFC tag, type not verified.
- **Access:** none.
- **Data:** NDEF URI `https://tag.spoolease.io/S1…`.
- **Integrity:** none.
- **Source:** OpenRFID `src/tag/spoolease/processor.py` (GPL-3.0).
- **Reader needs:** NDEF read.

### DFID (draft)

- **Tag:** NTAG213 (version A), NTAG215 (version B), "F08" (probably
  FM11RF08 MFC, not verified).
- **Access:** the body may be encrypted.
- **Data:** binary: plain header (magic `DF1DBABE`, FUID) + body.
- **Integrity:** CRC32 + optional RSA-1024.
- **Source:** draft, MIT.
- **Reader needs:** T2 or MFC.

## Printer vendor formats

### Bambu Lab

- **Tag:** ISO 14443-A MFC (FM11RF08S).
- **Access:** 16 sector keys = HKDF-SHA256 from the UID.
- **Data:** binary.
- **Integrity:** RSA signature in the data blocks; access bytes `87 87 87`
  forbid writing; only genuine dumps are accepted.
- **Source:** RE, RFID Tag Guide (no license).
- **Reader needs:** MFC auth with host-supplied keys, read 64 blocks; a clone
  needs a magic card whose UID can be written.
- **Magic cards and the AMS** (as reported by others, not tested by us):
  - Gen 1a/1b: not compatible, the AMS checks whether a tag answers the
    backdoor command 0x40 (RFID Tag Guide README; queengooborg's fork,
    `docs/WriteTags.md:36` @ea8c0b8).
  - Gen 2/CUID: "inconsistent or no longer works", the AMS writes block 0
    (`WriteTags.md:37`). On AMS 2 Pro firmware 03.00.21.29 the pattern
    written is `99640020000000003E000000F3630208`, which has a bad BCC
    (RFID-Tag-Guide issue #41, comment of 2026-10-12). CUID cards that
    enforce the access bits on block 0 survive.
  - Gen 3: not tested by the guide (`WriteTags.md:38`).
  - Gen 4, FUID: works (`WriteTags.md:39-40`).
  - UFUID: works after sealing (`hf 14a raw -a -k -b 7 40`, `-k 43`,
    `-k -c e100`, `-c 85000000000000000000000000000008`,
    `WriteTags.md:41, 116-119`).

### Snapmaker U1

- **Tag:** ISO 14443-A MFC only (stock firmware checks SAK 0x08).
- **Access:** key A and key B per sector = HKDF-SHA256(IKM = UID[0:4],
  salt A/B, info `key_a_<n>` / `key_b_<n>`, 6 bytes); the salts are in
  Snapmaker's GPL source.
- **Data:** binary LE, sectors 1–2.
- **Integrity:** RSA-2048 PKCS#1 v1.5/SHA-256 over bytes 0–639 (sectors
  0–9, trailers rebuilt as keyA ‖ `87 87 87 69` ‖ keyB); signature in
  sectors 10–15. Keys can be derived, but nobody else can sign: the stock
  firmware rejects third-party tags.
- **Source:** vendor source, GPL-3.0.
- **Reader needs:** MFC auth with key A on all 16 sectors, read 48 data
  blocks.

No other Snapmaker RFID format was found.

### Creality CFS

- **Tag:** ISO 14443-A MFC, 4-byte UID; blocks 4–6 (48 bytes).
- **Access:** sector 1: key A = key B = first 6 bytes of
  AES-128-ECB(UID × 4, secret key); other sectors `FFFFFFFFFFFF`.
- **Data:** 48 ASCII characters, AES-128-ECB with a second secret key
  (plaintext also seen).
- **Integrity:** no CRC or signature; community apps write tags (printer
  acceptance not verified).
- **Source:** RE, no license.
- **Reader needs:** MFC auth of sector 1 with a host-computed key; write the
  trailer block 7.

Creality SPARKX i7/i8: has an RFID module, format unknown.

### Anycubic ACE Pro

- **Tag:** ISO 14443-A; native Ultralight C, NTAG213/215/216 work; at least
  36 pages.
- **Access:** none documented.
- **Data:** raw pages 4–31, LE, magic `7B 00 65 00` at page 4.
- **Integrity:** none; according to SimplyPrint only a SKU check.
- **Source:** RE, no license.
- **Reader needs:** T2 read/write of pages 4–31.

### QIDI Box

- **Tag:** ISO 14443-A MFC (FM11RF08S according to the community).
- **Access:** default key `FFFFFFFFFFFF` (BoxRFID also tries
  `D3F7D3F7D3F7`).
- **Data:** block 4: byte 0 material, byte 1 color, byte 2 manufacturer,
  rest 0x00.
- **Integrity:** none; third-party tags accepted (SimplyPrint).
- **Source:** official QIDI wiki (not reachable, license unknown); MIT
  community app.
- **Reader needs:** MFC auth + read/write of block 4.

### Elegoo CANVAS

Centauri Carbon with CANVAS.

- **Tag:** ISO 14443-A NTAG213; CANVAS reads pages 0–44.
- **Access:** real tags have no password (SimplyPrint); the official guide
  claims the password `A0A1A2A3`.
- **Data:** official guide: binary from page 4. Real tags: NDEF URI at pages
  4–9, raw BE data at pages 16–24 (header `36 EE EE EE EE`).
- **Integrity:** none; third-party tags accepted, the printer always shows
  "ELEGOO".
- **Source:** official guide (no license, contradicts real tags) + RE.
- **Reader needs:** T2 read of pages 0–44; PWD_AUTH only if the official
  guide is right.

### UltiMaker

S5/S7/S8 Material Station.

- **Tag:** ISO 14443-A, NTAG216 on original tags (the community writer also
  accepts NTAG215); 228-byte image.
- **Access:** not documented.
- **Data:** raw NDEF message directly at page 4, **without Type 2 TLV**.
  Records:
  - `ultimaker.nl:material` (108 bytes: version, serial, timestamp,
    material GUID, station ID, batch);
  - `Sig` (`20 00`, marker only);
  - 2 × `ultimaker.nl:stat` (20 bytes BE: unit, total, remaining, usage
    seconds).
- **Integrity:** CRC-8 (polynomial 0x07) per stat record, no cryptography. A
  community app writes tags; analysed only against S5 FW 9.0.3-R1 and S8
  FW 11.2.4; NTAG215 not tested on a printer.
- **Source:** RE: SpoolMakerAndroid (GPL-3.0), a gist (no license).
- **Reader needs:** raw T2 read/write from page 4; a standard NDEF reader
  fails because the TLV is missing.

### MakerBot METHOD

- **Tag:** ISO 15693, 4-byte blocks; IC unknown.
- **Access:** none seen (the cloner writes without a password).
- **Data:** binary, layout not published; the cloner writes 7 blocks
  (28 bytes) of fixed data per material and color.
- **Integrity:** unknown. The same bytes go onto any tag, so the data is
  probably not bound to the UID (inference).
- **Source:** RE: GO3R/Makerbot-RFID-Cloner (GPL-3.0); the author withholds
  the layout.
- **Reader needs:** ISO 15693 inventory, GET SYSTEM INFO, READ/WRITE SINGLE
  BLOCK.

### XYZprinting

da Vinci Jr / Mini.

- **Tag:** ISO 14443-A NTAG213.
- **Access:** PWD_AUTH; password (page 43) and PACK (page 44) are derived
  from the UID by an unpublished algorithm.
- **Data:** remaining length plus checksums in pages 21–23.
- **Integrity:** newer firmware locks empty tags irreversibly; Jr firmware
  ≥ 2.2.7 rejects reset tags; no known way to write new tags.
- **Source:** forum RE (Soliforum), Hackaday 2016.
- **Reader needs:** T2 read/write + PWD_AUTH with a host-supplied password.

Older da Vinci 1.0 spools use a contact EEPROM, not RF.

### Dremel 3D45

- **Tag:** RFID on Dremel spools (material, remaining amount); chip unknown.
- **Access, data:** unknown.
- **Integrity:** only Dremel spools are recognised.
- **Source:** Dremel FAQ PDF, 3Dnatives review.
- **Reader needs:** unknown.

Dremel 3D40: unknown.

### Raise3D Pro3 HS

- **Tag:** "RFID chips", chip unknown.
- **Access:** unknown.
- **Data:** unknown; the printer reads type and color and writes back the
  used weight (FW 1.8.3.708, 2024-07-19).
- **Integrity:** unknown.
- **Source:** Raise3D release notes.
- **Reader needs:** read + write, details unknown.

### Flashforge AD5X / IFS

- No evidence of RFID found.
- Creator 5/5 Pro have no reader; the official firmware talks to external
  TigerTag readers.

## Vendors without RF tags found

- Sovol and Kingroon: no evidence of RFID found (not certain).
- Polymaker: unknown; listed in TigerTag's brand-ID table (README:874) but
  not among brands shipping chips (README:156).

Overview lists (no "awesome" list exists): SimplyPrint "All about NFC/RFID
for filament spools", TigerTag's comparison table (README:292–306),
OpenRFID's processor list in `src/tag/`.

## Resetting tags

Researched 2026-12-10 for *Diagnostics → Reset tag*.

- **MIFARE Classic transport state:** keys `FFFFFFFFFFFF`, access bits
  `FF0780`, GPB `69`, data `00`. Proxmark3 writes the same trailer on every
  wipe (`client/src/mifare/mifarehost.c:1095-1148` `mf_chinese_wipe`,
  `hf mf wipe` in `cmdhfmf.c:9029-9200`, commit `a40cdad`).
- **Trailer rights:** NXP MF1S50YYX_V1 Table 7. Bambu `87 87 87` = data
  `010` (read-only), trailer `101` (only key B may write the access bits,
  keys never). AN1304 NDEF/MAD trailers are `011` (key B writes all).
- **Gen 1a / unsealed UFUID:** backdoor 40/43, then writes without keys
  (`hf mf cwipe`). After sealing only normal writes with keys
  (Proxmark3 `doc/magic_cards_notes.md:1383-1410`).
- **Gen 4 GTU:** no `hf mf g` wipe command; the script
  `client/luascripts/hf_mf_ultimatecard.lua:988-1016` writes every block
  with `CF <pwd> CD <block> <data>`, default password `00000000`.
- **Gen 2/CUID, FUID (locked):** normal writes with keys only
  (`hf mf wipe --gen2`). **GDM:** `hf mf gdmwipe`
  (`cmdhfmf.c:11594-11735`), not implemented in OmniSpool.
- **Bambu originals (FM11RF08S):** Proxmark3
  `client/pyscripts/fm11rf08s_full.py:2` names FM11RF08S for Bambu tags.
  The backdoor key `A396EFA4E24F` (authentication command 64h/65h,
  `include/mifare.h:24-28`, `cmdhfmfsen.c:154-159`) is used for reading;
  keys read back as `00` (`client/pyscripts/mf_backdoor_dump.py`).
  Unknown: whether the FM11RF08S lets key B change `87 87 87` (no data
  sheet found) and whether the RC522 MFAuthent accepts 64h (data sheet
  Rev. 3.9 §10.3.1.9 lists only 60h/61h).
- **NTAG213/215/216** (NXP data sheet Rev. 3.2): delivery content §8.5.6
  Tables 5–7 (NTAG213 `0103A00C 340300FE`, NTAG215/216 `0300FE00`, the rest
  not defined); configuration defaults Table 11 (AUTH0 `FF`, ACCESS `00`,
  PWD `FFFFFFFF`, PACK `0000`). Static lock bits and the CC are OR-written
  and irreversible (§8.5.2, §8.5.4); CFGLCK locks CFG0/CFG1 for good
  (Table 11). Writes at or above AUTH0 without PWD_AUTH get a NAK (§10.4).

## Secret keys

The Creality and Snapmaker secrets exist only in community or vendor code.
OmniSpool must not ship them; OpenRFID lets the user enter them and checks
only their SHA-256. Bambu Lab key derivation uses only publicly documented
parameters (see THIRD_PARTY_NOTICES.md).

## Open questions

- Flashforge AD5X/IFS: RFID or not.
- Whether ACE 2 Pro and Centauri Carbon 2 CANVAS use the same formats.
- Printer acceptance of community-written Creality tags.
- Dremel and Raise3D: chip and format.

## Sources

- OpenSpool: https://github.com/spuder/OpenSpool @c060a06, files as cited.
- Snapmaker U1 extended firmware:
  https://github.com/paxx12-snapmaker-u1/SnapmakerU1-Extended-Firmware,
  files as cited.
- OpenPrintTag (MIT): https://github.com/prusa3d/OpenPrintTag @979482192cd3:
  `docs_src/nfc_technical_details.md` lines 9, 23, 101–113;
  `docs_src/nfc_data_format.md` lines 51–93, 122–130;
  `data/config_nfcv.yaml`; `data/write_protection_enum.yaml`;
  `data/main_fields.yaml`; `utils/*.py`; `tests/`; `requirements.txt`.
- ST DS13519 Rev 9 (ST25DV04KC/16KC/64KC), st.com, loaded 2026-12-18.
- NXP SL2S2602 Rev 4.2 (ICODE SLIX2):
  https://www.nxp.com/docs/en/data-sheet/SL2S2602.pdf
- Proxmark3 @4f771a39 (numbers only):
  https://github.com/RfidResearchGroup/proxmark3
  `client/src/crypto/originality.c` lines 133–136 (GPL-3.0-or-later);
  `tools/recover_pk.py` lines 165–171 (MIT).
- TigerTag @aa060ec2cf35: https://github.com/TigerTag-Project/TigerTag-RFID-Guide
  `README.md` lines 227, 393, 573–605, 1194–1206; `LICENSING.md` lines 29–32.
- OpenTag3D: https://github.com/GooborgStudios/OpenTag3D `spec.md` lines
  14–24, 51–53, 178; `_data/spec.json`.
- Eryone: https://github.com/Eryoneoffical/RFID_Web
- SpoolEase, OpenRFID @302f63e32b30: https://github.com/suchmememanyskill/OpenRFID
  `src/tag/{snapmaker,creality,anycubic,elegoo,qidi,spoolease}/processor.py`.
- DFID: https://github.com/elitemtc/DFID
- Bambu Lab: https://github.com/Bambu-Research-Group/RFID-Tag-Guide
  (README, issue #41); magic cards:
  https://github.com/queengooborg/Bambu-Lab-RFID-Tag-Guide/blob/ea8c0b86669a6b8b7bc0dded7e39db94e91e8ea5/docs/WriteTags.md
- ESPHome: https://github.com/esphome/esphome @2025.8.1 (4dc11f05) and
  2026.11.2, `esphome/components/nfc/nfc.cpp`,
  `esphome/components/pn532/{pn532.cpp,pn532.h,pn532_mifare_classic.cpp}`;
  commit 6c501000 (PR #19591).
- Snapmaker: https://github.com/Snapmaker/u1-klipper
  `klippy/extras/fm175xx_reader.py` lines 137–139, 815–851, 943–961;
  `klippy/extras/filament_protocol.py` lines 334–371;
  https://github.com/DnG-Crafts/U1-RFID (keys derivable, cannot sign).
- Creality: https://github.com/DnG-Crafts/K2-RFID
  `Arduino/ESP8266/Spool_ID/Spool_ID.ino` lines 132–186;
  https://github.com/Bambu-Research-Group/RFID-Tag-Guide/blob/main/CrealityRfid.md
- Anycubic: https://github.com/DnG-Crafts/ACE-RFID;
  https://simplyprint.io/features/filament-management/nfc/anycubic
- QIDI: https://wiki.qidi3d.com/en/QIDIBOX/RFID (not reachable);
  https://github.com/alexk42/qidi-filament-nfc-flipper;
  https://github.com/TinkerBarn/BoxRFID `Phyton/source/box-rfid-V1.0.py`
  lines 99–103;
  https://help.simplyprint.io/en/article/the-qidi-material-standard-nfcrfid-for-the-qidi-box-ns0c8d/
- Elegoo: https://github.com/elegooofficial/ELEGOO-RFID-Tag-Guide README
  lines 80–112; https://github.com/DnG-Crafts/ELG-RFID;
  https://help.simplyprint.io/en/article/the-elegoo-material-standard-nfcrfid-for-elegoo-spools-r97p7d/
- UltiMaker: https://github.com/joker-mik/SpoolMakerAndroid `docs/FORMAT.md`,
  `docs/research/README.md`; https://f-droid.org/packages/de.spoolmaker.android/;
  https://gist.github.com/gandy92/a7eef12009045f7b3fc01d778c3b79a7
- MakerBot: https://github.com/GO3R/Makerbot-RFID-Cloner (README; `V2.3.zip`,
  `Makerbot_RFIDV2.3.ino` lines 29–37, 140–163, 339–350)
- XYZprinting: https://www.soliforum.com/post/128979/;
  https://hackaday.com/2016/01/12/hacking-chipped-3d-printer-filament-on-the-da-vinci-printer;
  https://github.com/voltivo/davinci_filament_reset_arduino
- Dremel: https://www.dremel.com/binaries/content/assets/dremel/uk/digilab/faqs-final-update.pdf;
  https://www.3dnatives.com/en/digilab-3d45-3d-printer-review-dremel-211020195/amp/
- Raise3D: https://www.raise3d.com/?p=57930
- Flashforge: https://github.com/TigerTag-Project/FlashForge-TigerTag-Creator5-Firmware-Lan-and-Cloud
- Sovol: https://www.cnx-software.com/2026/07/29/sovol-m1d-hybrid-idex-3d-printer-features-6-interchangeable-toolheads-for-multi-color-and-multi-material-prints/
- Overviews: https://help.simplyprint.io/en/article/19luyni/;
  https://github.com/TigerTag-Project/TigerTag-RFID-Guide
