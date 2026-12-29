"""Bambu-Lab-RFID-Library -> data/bambu_dumps.bin.

Source: <material>/<filament name>/<color>/[<UID folder>/]*-dump.json
Output, read by OscBambuPack.cpp (numbers: 32 bit, low byte first):
  8 bytes   "OSBAMBU1"
  20 bytes  date of the source, 2026-12-04T14:42:53Z
  4 bytes   size of the index
  4 bytes   number of dumps
  index     {"materials": {MAT: {"NAME / COLOR": [UID, ...]}}}
  dumps     1024 bytes each, sorted by UID (their first 4 bytes)

Keys that follow from the UID are 00; the program fills them in again
(Dump::addDerivedKeys). It does so for keys the source has as 00, too:
the reader of that dump did not know them.

Duplicate UIDs: the first in sorted order counts.
Dumps missing in the source are removed.
The program converts by the same rules: OscDataBambu.cpp.
"""
import hashlib
import hmac
import json
import os
import re
import struct
from pathlib import Path

HEX32 = re.compile(r"[0-9A-Fa-f]{32}")
UID_RE = re.compile(r"[0-9A-Fa-f]{8}")
MAGIC = b"OSBAMBU1"
HEAD = struct.Struct("<8s20sII")
DUMP_SIZE = 64 * 16
NO_KEY = bytes(6)
MASTER = bytes.fromhex("9a759cf2c4f7caff222cb9769b41bc96")


def derive_keys(uid, info):
    """HKDF-SHA256 (RFC 5869), as deriveKeys in OscBambu.cpp."""
    prk = hmac.digest(MASTER, uid, hashlib.sha256)
    okm = part = b""
    for i in range(1, 4):
        part = hmac.digest(prk, part + info + bytes([i]), hashlib.sha256)
        okm += part
    return [okm[i:i + 6] for i in range(0, 16 * 6, 6)]


def key_places(data):
    """(offset, derived key) of all 32 keys."""
    for start, info in ((48, b"RFID-A\0"), (58, b"RFID-B\0")):
        for sector, key in enumerate(derive_keys(data[:4], info)):
            yield start + sector * 64, key


def without_derived(data):
    out = bytearray(data)
    for at, key in key_places(data):
        if out[at:at + 6] == key:
            out[at:at + 6] = NO_KEY
    return bytes(out)


def with_derived(data):
    out = bytearray(data)
    for at, key in key_places(data):
        if out[at:at + 6] == NO_KEY:
            out[at:at + 6] = key
    return bytes(out)


def read_dump(path):
    """1024 bytes, None if invalid."""
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    if not isinstance(data, dict) or not isinstance(data.get("Card"), dict):
        return None
    uid, blocks = data["Card"].get("UID"), data.get("blocks")
    if not isinstance(uid, str) or not UID_RE.fullmatch(uid) or not isinstance(blocks, dict):
        return None
    out = b""
    for i in range(64):
        b = blocks.get(str(i))
        if not isinstance(b, str) or not HEX32.fullmatch(b):
            return None
        out += bytes.fromhex(b)
    # The program finds it by block 0
    return out if out[:4] == bytes.fromhex(uid) else None


def read_pack(path):
    """(date, index, {UID: dump}), None if there is no valid file."""
    try:
        raw = path.read_bytes()
        magic, date, index_size, count = HEAD.unpack_from(raw)
        first = HEAD.size + index_size
        if magic != MAGIC or len(raw) != first + count * DUMP_SIZE:
            return None
        index = json.loads(raw[HEAD.size:first])
    except (OSError, ValueError, struct.error):
        return None
    dumps = (raw[at:at + DUMP_SIZE] for at in range(first, len(raw), DUMP_SIZE))
    return date.decode("ascii"), index, {d[:4].hex().upper(): d for d in dumps}


def parse(src_dir, out_path, source):
    src_dir, out_path = Path(src_dir), Path(out_path)
    date = source["date"].encode("ascii")
    if len(date) != 20:
        raise ValueError(f"no full date: {source['date']!r}")

    materials, dumps, unreadable = {}, {}, set()
    skipped = dup = 0
    for root, dirs, files in os.walk(src_dir):
        dirs[:] = sorted(d for d in dirs if not d.startswith("."))
        rel = Path(root).relative_to(src_dir).parts
        if len(rel) < 3:  # material/name/color missing
            continue
        for fn in sorted(files):
            if not fn.endswith("-dump.json"):
                continue
            data = read_dump(Path(root) / fn)
            if data is None:
                skipped += 1
                named = re.fullmatch(r"hf-mf-([0-9A-Fa-f]{8})-dump\.json", fn)
                if named:
                    unreadable.add(named[1].upper())
                continue
            uid = data[:4].hex().upper()
            if uid in dumps:
                dup += 1
                continue
            material, name, color = rel[:3]
            materials.setdefault(material, {}).setdefault(f"{name} / {color}", []).append(uid)
            dumps[uid] = without_derived(data)

    if not dumps:  # wrong path or new layout: replace nothing
        raise ValueError(f"no valid dumps in {src_dir} ({skipped} skipped)")
    old = (read_pack(out_path) or ("", {}, {}))[2]
    # Still in the source, only unreadable now
    lost = sorted(unreadable & old.keys() - dumps.keys())
    if lost:
        raise ValueError(f"unreadable in the source, would be removed here: {', '.join(lost)}")

    index = json.dumps({"materials": materials}, separators=(",", ":")).encode("ascii")
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_bytes(HEAD.pack(MAGIC, date, len(index), len(dumps)) + index
                         + b"".join(dumps[uid] for uid in sorted(dumps)))
    return {
        "dumps": len(dumps),
        "new or changed": sum(old.get(uid) != data for uid, data in dumps.items()),
        "skipped": skipped,
        "duplicate": dup,
        "removed": len(old.keys() - dumps.keys()),
        "filaments and colors": sum(len(c) for c in materials.values()),
    }
