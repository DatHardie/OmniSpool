# Supported tags

**Diagnostics → Tag info** shows what the tag on your reader can do. A tag that does not fit is
left untouched, and OmniSpool says why. The diagnostics functions are made for every tag in this
table.

✅ works, tested by us on hardware ([test status](test-status.md)) ·
☑️ implemented, not tested · ❌ not possible (reason given) · ⏳ planned

OpenPrintTag needs an NFC-V tag; all other tags in this table are ❌ for it. TigerTag needs an NTAG213,
NTAG215 or NTAG216; the tags after "Other Type 2 tags" are ❌ for it.

| Tag | Spoolman | OpenSpool | TigerTag | Bambu Lab |
|-----|----------|-----------|----------|-----------|
| NTAG215, NTAG216 | ☑️ | ☑️ read, write, protect | ☑️ read, write | ❌ not MIFARE Classic |
| NTAG213 | ☑️ | ☑️ if the data fits (144 bytes) | ☑️ read, write | ❌ |
| NTAG21x of other vendors (e.g. Feiju) and clones⁶ | ✅ (clone) | ✅ read, write, password, with a warning (clones); ☑️ permanent lock | ✅ read, write (NTAG213) | ❌ |
| Certified TigerTag+ of a manufacturer⁷ | ☑️ | ☑️ | ✅ read (one tag); ☑️ write, after a question | ❌ |
| MIFARE Ultralight, other Type 2 tags | ☑️ | ⏳ | ☑️ read; ❌ write | ❌ |

| Tag | Spoolman | OpenSpool | Bambu Lab |
|-----|----------|-----------|-----------|
| MIFARE Classic 1K/4K, UID fixed | ☑️ | ✅ read, write, password (1K); ☑️ 4K, permanent lock¹ | ❌ UID cannot be changed |
| MIFARE Mini | ☑️ | ❌ needs 1K or 4K | ❌ |
| Bambu Lab original (MIFARE Classic 1K, FM11RF08S) | ☑️ | ❌ sectors are read-only | ✅ read (one tag); write never⁵ |
| Magic Gen 4 GTU (1K, 4-byte UID) | ☑️ | ☑️ as MIFARE Classic¹ | ☑️ clone target |
| Magic UFUID / USCUID (1K) | ☑️ | ☑️ as MIFARE Classic¹ | ☑️ clone target, sealed after writing |
| Magic FUID (1K) | ☑️ | ☑️ as MIFARE Classic¹ | ☑️ clone target, UID only once |
| Magic Gen 2 / CUID (1K) | ✅ | ✅ as MIFARE Classic¹ | ✅ clone target with warning² |
| Magic Gen 1a/1b (1K) | ☑️ | ☑️ as MIFARE Classic¹ | ❌ the AMS rejects them³ |
| Magic Gen 3, GDM | ☑️ | ☑️ as MIFARE Classic¹ | ⏳ not implemented |
| NFC-V / ISO 15693 (ICODE SLIX2, ST25DV)⁴ | ☑️ | ❌ not NTAG or MIFARE Classic | ❌ |

| NFC-V tag⁴ | OpenPrintTag |
|---|---|
| ICODE SLIX2⁶ | ✅ read, write, password; ☑️ permanent lock |
| Other NFC-V tags (e.g. ICODE SLIX, ST25DV) | ☑️ read, write; no protection, and a password set by another program is not detected; small tags hold fewer fields |

¹ Of the known OpenSpool readers, only OpenSpool's ESPHome firmware reads MIFARE Classic
tags, with a 7-byte UID only from ESPHome 2026.10.0 on.

² The AMS can overwrite these cards and make them unusable
([RFID Tag Guide issue #41](https://github.com/Bambu-Research-Group/RFID-Tag-Guide/issues/41)).
OmniSpool warns and [checks the card](user-guide.md#bambu-lab).

³ The AMS recognizes these cards and refuses them
([RFID Tag Guide](https://github.com/Bambu-Research-Group/RFID-Tag-Guide)).

⁴ Not with an RC522, see [reader modules](hardware/README.md#reader-modules).

⁵ The data on original tags is write-protected.

⁶ OmniSpool reads the NXP signature of an NTAG or ICODE SLIX2 and warns when it is missing or
invalid: such a tag may behave differently. Three NTAG clones we tried (NTAG213, 215, 216) applied
a new password only after they left the reader. OmniSpool restarts the tag after a password change
and checks that the password protects. Boards with an 8-bit AVR do not read the signature. ICODE
SLIX2: NXP does not publish the key; OmniSpool uses the one from Proxmark3. It fits the one SLIX2
we tried.

⁷ Its signature belongs to the tag and its data: only TigerTag can make it. Every write deletes it for good;
the OpenSpool tab does not ask about it.

## Which tag to choose

- **OpenSpool**: NTAG215 or NTAG216. The data usually does not fit on an NTAG213.
- **OpenPrintTag**: ICODE SLIX2, the tag the format is made for.
- **TigerTag**: NTAG213, NTAG215 or NTAG216; the data needs 144 bytes.
- **Spoolman**: any tag, only its UID is used.
- **Bambu Lab clones**: a magic card from the table above.
