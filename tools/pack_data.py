#!/usr/bin/env python3
"""Packs data/ for the branch "data": app and CLI load it from there.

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
FILES = {"openspool": "filament_db.json", "openprinttag": "openprinttag_db.json", "tigertag": "tigertag/index.tsv",
         "bambu": "bambu_dumps.bin"}
# Columns after the number, tools/parsers/tigertag.py
TIGERTAG = {
    "product": ("series", "name", "sku", "material", "aspect 1", "aspect 2", "diameter", "weight", "nozzle min",
                "nozzle max", "dry temp", "dry time", "bed min", "bed max", "color", "alpha", "color 2", "color 3"),
    "material": ("type", "name", "family", "nozzle min", "nozzle max", "dry temp", "dry time", "bed min", "bed max"),
    "aspect": ("colors", "name"),
    "brand": ("filament", "name"),
}

README = """# Databases of OmniSpool

Made every day by `.github/workflows/data.yml` in [OmniSpool](https://github.com/DatHardie/OmniSpool);
app and omnispool-cli load them from here. `index.json` names the files, each a zlib stream (RFC 1950).

- `openspool`: filaments of [SpoolmanDB](https://github.com/Donkie/SpoolmanDB), MIT License, see below
- `openprinttag`: materials of the
  [OpenPrintTag Material Database](https://github.com/OpenPrintTag/openprinttag-database), MIT License, see below
- `tigertag`: products, brands and materials of the
  [TigerTag-RFID-Guide](https://github.com/TigerTag-Project/TigerTag-RFID-Guide) (`database/`),
  [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)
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


def check_date(file, date):
    if not re.fullmatch(r"\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ", date):
        raise ValueError(f"{file}: no full date: {date!r}")


def bundle(folder):
    """data/tigertag as one file.

    OSTIGER1, date (20 bytes), then name<TAB>size<LF> and the bytes
    of each file, index.tsv last.
    """
    index = (folder / "index.tsv").read_bytes()
    files = {p.name: p.read_bytes() for p in folder.glob("*.tsv") if p.name != "index.tsv"}
    rows = [line.split(b"\t") for line in index.split(b"\n")]
    listed = {f"{int(row[1])}.tsv" for row in rows if row[0] == b"file"}
    # Only names that the program stores
    if listed != files.keys() or not all(re.fullmatch(r"\d{1,5}\.tsv", name) and int(name[:-4]) < 65536 for name in files):
        raise ValueError(f"tigertag: index.tsv does not fit the files: {sorted(listed ^ files.keys())}")
    date = rows[0][-1].decode()
    check_date("tigertag/index.tsv", date)
    parts = [b"OSTIGER1", date.encode()]
    for name in sorted(files, key=lambda name: int(name[:-4])) + ["index.tsv"]:
        content = files.get(name, index)
        parts += [f"{name}\t{len(content)}\n".encode(), content]
    return b"".join(parts)


def unbundle(raw):
    """The files of bundle() by name."""
    files, at = {}, 28
    while at < len(raw):
        start = raw.index(b"\n", at) + 1
        name, size = raw[at:start].decode().split("\t")
        at = start + int(size)
        files[name] = raw[start:at]
    return files


def read(data_dir, name):
    return bundle(data_dir / "tigertag") if name == "tigertag" else (data_dir / FILES[name]).read_bytes()


def split(name, raw):
    """(date, content without date and commit)"""
    if name == "bambu":  # tools/parsers/bambu.py
        return raw[8:28].decode("ascii"), raw[:8] + raw[28:]
    if name == "tigertag":
        files = unbundle(raw)
        rows = [line.split(b"\t") for line in files["index.tsv"].split(b"\n")[1:]]
        # Without size, checksum and name at the source
        files["index.tsv"] = [row[:3] if row[0] == b"file" else row for row in rows]
        return raw[8:28].decode("ascii"), files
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
    if name == "tigertag":  # also in index.tsv
        raw = re.sub(rb"(\ntigertag\t\d+\t)[^\n]*", rb"\g<1>" + date.encode("ascii"), raw, count=1)
    if name in ("bambu", "tigertag"):
        return raw[:8] + date.encode("ascii") + raw[28:]
    return re.sub(rb'("updated": ?")[^"]*', rb"\g<1>" + date.encode("ascii"), raw, count=1)


def next_second(date):
    return (datetime.strptime(date, "%Y-%m-%dT%H:%M:%SZ") + timedelta(seconds=1)).strftime("%Y-%m-%dT%H:%M:%SZ")


def counts(name, raw):
    """How much is in it, by kind of content."""
    if name == "bambu":
        return Counter(dumps=int.from_bytes(raw[32:36], "little"))
    if name == "tigertag":
        found = Counter()
        for file, content in unbundle(raw).items():
            for line in content.decode().split("\n")[:-1]:
                kind, _, *values = (line if file == "index.tsv" else f"product\t{line}").split("\t")
                if kind in TIGERTAG:
                    found[f"{kind}s"] += 1
                    found.update(f"{kind} {column}" for column, value in zip(TIGERTAG[kind], values)
                                 if value not in ("", "0"))
        return found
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
        raw = read(data_dir, name)
        date, content = split(name, raw)
        check_date(file, date)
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
