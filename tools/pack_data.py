#!/usr/bin/env python3
"""Packs data/ for the branch "data": app and display load it from there.

Writes one zlib file (RFC 1950) per tag type, index.json, README.md
and the license of the Bambu Lab dumps.
  python tools/pack_data.py FOLDER [--previous FOLDER]

--previous: what the branch has now. A type whose data did not change
keeps its file and date, so nobody loads it again. The files of the
previous index stay once more: raw.githubusercontent.com hands out the
old index.json for some minutes.
A type that lost more than a tenth (a source changed its format) keeps
its file, too, and the exit code is 3; --fewer takes it anyway.
"""
import argparse
import hashlib
import json
import re
import sys
import zlib
from collections import Counter
from datetime import datetime, timedelta
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
# Names and files as in OscDatabase.cpp
FILES = {"openspool": "filament_db.json", "openprinttag": "openprinttag_db.json", "bambu": "bambu_dumps.bin"}

README = """# Databases of OmniSpool

Made every day by `.github/workflows/data.yml` in [OmniSpool](https://github.com/DatHardie/OmniSpool);
app and display load them from here. `index.json` names the files, each a zlib stream (RFC 1950).

- `openspool`: filaments of [SpoolmanDB](https://github.com/Donkie/SpoolmanDB), MIT License, see below
- `openprinttag`: materials of the
  [OpenPrintTag Material Database](https://github.com/OpenPrintTag/openprinttag-database), MIT License, see below
- `bambu`: tag dumps of the
  [Bambu-Lab-RFID-Library](https://github.com/queengooborg/Bambu-Lab-RFID-Library) by queengooborg and contributors,
  [GNU General Public License v3.0](GPL-3.0.txt)

OmniSpool converted all of them (`tools/parsers` there) and kept only what it uses.

## SpoolmanDB

```
{spoolmandb}
```

## OpenPrintTag Material Database

```
{openprinttagdb}
```
"""


def split(name, raw):
    """(date, content without date and commit)"""
    if name == "bambu":  # tools/parsers/bambu.py
        return raw[8:28].decode("ascii"), raw[:8] + raw[28:]
    data = json.loads(raw)
    date = data.pop("updated")
    del data["source"]
    return date, data


def read_index(folder):
    path = folder / "index.json" if folder else None
    return json.loads(path.read_text(encoding="utf-8")) if path and path.exists() else {}


def packed_before(folder, entry):
    """The unpacked file, None if not as in the index."""
    try:
        raw = zlib.decompress((folder / entry["file"]).read_bytes())
    except (OSError, zlib.error):
        return None
    return raw if hashlib.sha256(raw).hexdigest() == entry["sha256"] else None


def dated(name, raw, date):
    """The file with another date."""
    if name == "bambu":
        return raw[:8] + date.encode("ascii") + raw[28:]
    return re.sub(rb'("updated": ?")[^"]*', rb"\g<1>" + date.encode("ascii"), raw, count=1)


def next_second(date):
    return (datetime.strptime(date, "%Y-%m-%dT%H:%M:%SZ") + timedelta(seconds=1)).strftime("%Y-%m-%dT%H:%M:%SZ")


def counts(name, raw):
    """How much is in it, by kind of content."""
    if name == "bambu":
        return Counter(dumps=int.from_bytes(raw[32:36], "little"))
    makers = json.loads(raw)["manufacturers"]
    colors = [c for m in makers for c in m["colors"]]
    return Counter(key for c in colors for key, value in c.items() if value) + Counter(
        manufacturers=len(makers), colors=len(colors))


def losses(name, before, raw):
    """What shrank by more than a tenth: "temp: 8694 -> 0"."""
    now = counts(name, raw)
    return [f"{key}: {n} -> {now[key]}" for key, n in counts(name, before).items() if now[key] < 0.9 * n]


def pack(data_dir, out_dir, previous=None, kept=None):
    """Returns the index. kept: gets what lost too much; None takes it."""
    out_dir.mkdir(parents=True, exist_ok=True)
    old, index = read_index(previous), {}
    for entry in old.values():
        if (previous / entry["file"]).exists():
            (out_dir / entry["file"]).write_bytes((previous / entry["file"]).read_bytes())
    for name, file in FILES.items():
        raw = (data_dir / file).read_bytes()
        date, content = split(name, raw)
        if not re.fullmatch(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ", date):
            raise ValueError(f"{file}: no full date: {date!r}")
        before = packed_before(previous, old[name]) if name in old else None
        lost = losses(name, before, raw) if before and kept is not None else []
        if lost:
            kept[name] = lost
        if lost or (before and split(name, before)[1] == content):
            index[name] = old[name]
            continue
        # A parser changed: only newer dates are loaded
        if name in old and date <= old[name]["date"] and hashlib.sha256(raw).hexdigest() != old[name]["sha256"]:
            date = next_second(old[name]["date"])
            raw = dated(name, raw, date)
        packed, sha256 = zlib.compress(raw, 9), hashlib.sha256(raw).hexdigest()
        index[name] = {"file": f"{name}-{sha256[:12]}.z", "date": date, "packed": len(packed), "size": len(raw),
                       "sha256": sha256}
        (out_dir / index[name]["file"]).write_bytes(packed)
    (out_dir / "index.json").write_text(json.dumps(index, indent=1) + "\n", encoding="utf-8", newline="\n")
    licenses = ROOT / "firmware" / "images" / "licenses"
    # Both OpenPrintTag repositories have the same text
    texts = {key: (licenses / file).read_text(encoding="utf-8").strip()
             for key, file in (("spoolmandb", "SpoolmanDB.txt"), ("openprinttagdb", "OpenPrintTag.txt"))}
    (out_dir / "GPL-3.0.txt").write_bytes((ROOT / "data" / "GPL-3.0.txt").read_bytes())
    (out_dir / "README.md").write_text(README.format(**texts), encoding="utf-8", newline="\n")
    return index


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("folder", type=Path, help="gets the files")
    ap.add_argument("--previous", type=Path, metavar="FOLDER", help="files of the last time")
    ap.add_argument("--fewer", action="store_true", help="also data that lost more than a tenth")
    args = ap.parse_args(argv)
    old = read_index(args.previous)
    kept = {}
    for name, entry in pack(ROOT / "data", args.folder, args.previous, None if args.fewer else kept).items():
        state = "unchanged" if entry == old.get(name) else "new"
        print(f"[{name}] {entry['date']}: {entry['size']} bytes, packed {entry['packed']}, {state}")
    for name, lost in kept.items():
        print(f"[{name}] kept the previous data, the new one lost too much: {', '.join(lost)}", file=sys.stderr)
    return 3 if kept else 0


if __name__ == "__main__":
    sys.exit(main())
