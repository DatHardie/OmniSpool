# Supported tags

**Tools → Analyse tag** shows which tag is on your reader. A tag that does not fit is
left untouched, and OmniSpool says why.

✅ [tested on hardware](test-status.md) · ☑️ implemented, not tested · ❌ not possible · ⏳ planned

**Spoolman** and the tools work with every tag on this page. Spoolman only uses the UID; tested with
NTAG and Gen 2/CUID.

## NTAG and other Type 2 tags

| Tag | OpenSpool | TigerTag |
|---|---|---|
| NTAG215, NTAG216 | ✅ | ✅ |
| NTAG213 | ✅ if the data fits | ✅ |
| Certified TigerTag+ | ☑️ | ✅ read, ☑️ write |
| MIFARE Ultralight and others | ⏳ | ☑️ read |

- We tested clones only, no NTAG from NXP. The permanent lock is not tested.
- **NTAG213** has 144 bytes, often too few for OpenSpool.
- **Clones and other makers** (e.g. Feiju): OmniSpool reads the NXP signature and warns when it is missing or
  invalid, because such a tag may behave differently. Boards with an 8-bit AVR do not read it.
- **Certified TigerTag+**: only TigerTag can make the signature. Every write deletes it for good, so
  OmniSpool asks first.

## MIFARE Classic

| Tag | OpenSpool | Bambu Lab |
|---|---|---|
| MIFARE Classic 1K | ✅ | ❌ |
| MIFARE Classic 4K | ☑️ | ❌ |
| MIFARE Mini | ❌ | ❌ |
| Bambu Lab original | ❌ | ✅ read |
| Magic Gen 2/CUID | ✅ | ✅ clone |
| Magic Gen 4 GTU | ☑️ | ☑️ clone |
| Magic UFUID/USCUID | ☑️ | ☑️ clone |
| Magic FUID | ☑️ | ☑️ clone |
| Magic Gen 1a, 1b | ☑️ | ❌ |
| Magic Gen 3, GDM | ☑️ | ⏳ |

- **OpenSpool** needs 1K or 4K. Of the known OpenSpool readers, only OpenSpool's ESPHome firmware reads these
  tags, with a 7-byte UID only from ESPHome 2026.10.0 on.
- **Bambu Lab clones** need a tag with 1K and a 4-byte UID that can be changed.
- **Bambu Lab originals** (FM11RF08S) are write-protected.
- **Gen 2/CUID**: the AMS can overwrite these tags and make them unusable
  ([RFID Tag Guide issue #41](https://github.com/Bambu-Research-Group/RFID-Tag-Guide/issues/41)).
  OmniSpool warns and [checks the tag](user-guide.md#bambu-lab).
- **UFUID** is sealed after writing. **FUID** takes a new UID only once.
- **Gen 1a, 1b**: the AMS recognizes and refuses them
  ([RFID Tag Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide)).

## NFC-V (ISO 15693)

| Tag | OpenPrintTag |
|---|---|
| ICODE SLIX2 | ✅ |
| ICODE SLIX, ST25DV and others | ☑️ without protection |

- An RC522 cannot read these tags, see [reader modules](hardware/README.md#reader-modules).
- **ICODE SLIX2**: the permanent lock is not tested. OmniSpool checks the NXP signature as with NTAGs.
- **Others**: a password set by another program is not detected. Small tags hold fewer fields.

## Which tag to choose

Which printer reads which format: [user guide](user-guide.md#which-tag-for-which-printer).

- **OpenSpool**: NTAG215 or NTAG216. The data usually does not fit on an NTAG213.
- **OpenPrintTag**: ICODE SLIX2, the tag the format is made for.
- **TigerTag**: NTAG213, NTAG215 or NTAG216; the data needs 144 bytes.
- **Spoolman**: any tag, only its UID is used.
- **Bambu Lab**: a magic tag from the table above.
