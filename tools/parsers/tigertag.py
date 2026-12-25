"""TigerTag (database/) -> data/tigertag/.

Writes index.tsv (materials, aspects, brands, list of files) and one
<brand id>.tsv per brand, lines of tab-separated fields. The program
converts updates by the same rules: OscTigerDb.cpp, OscTigerDbUpdate.cpp.
"""
import hashlib
import json
import re

FILAMENT = 142
NO_PRODUCT = 0xFFFFFFFF
# RFID_Data field -> largest value on the tag
RFID = {"id_material": 0xFFFF, "id_aspect1": 0xFF, "id_aspect2": 0xFF, "id_type": 0xFF, "data1": 0xFF,
        "data2": 0xFFFF, "data3": 0xFFFF, "data4": 0xFF, "data5": 0xFF, "data6": 0xFF, "data7": 0xFF,
        "color_r": 0xFF, "color_g": 0xFF, "color_b": 0xFF, "color_a": 0xFF}


def _load(path, sha256=None):
    try:
        raw = path.read_bytes()
        if sha256 is not None and hashlib.sha256(raw).hexdigest() != sha256:
            raise ValueError("wrong SHA-256")
        return json.loads(raw)
    except (OSError, ValueError) as e:
        raise ValueError(f"{path.name}: {e}") from None


def _text(value):
    return re.sub(r"[\x00-\x20]+", " ", value).strip(" ") if isinstance(value, str) else ""


def _number(row, key, largest):
    """null counts as 0; None if missing or out of range"""
    value = row.get(key, -1)
    if value is None:
        return 0
    return value if type(value) is int and 0 <= value <= largest else None


def _grams(text):
    """'1 kg', '0.5 kg', '750 g'; id_unit is wrong for kg"""
    match = re.fullmatch(r"(\d*)(?:\.(\d*))? (k?g)", text if isinstance(text, str) else "")
    if not match:
        return 0
    thousandths = int((match[1] or "0") + ((match[2] or "") + "000")[:3])
    grams = thousandths if match[3] == "kg" else (thousandths + 500) // 1000
    return grams if grams <= 0xFFFFFF else 0


def _line(*fields):
    return "\t".join(str(f) for f in fields) + "\n"


def _product(row):
    data = row.get("RFID_Data") if isinstance(row, dict) else None
    if not isinstance(data, dict):
        return None
    number = _number(row, "id", NO_PRODUCT - 1)
    v = {key: _number(data, key, largest) for key, largest in RFID.items()}
    if not number or None in v.values() or v["id_type"] != FILAMENT:
        return None

    def more(n):
        rgb = [_number(data, f"color_{c}{n}", 0xFF) for c in "rgb"]
        return "" if None in rgb or not any(rgb) else "%02X%02X%02X" % tuple(rgb)

    return _line(number, _text(row.get("series")), _text(row.get("name")), _text(row.get("sku")), v["id_material"],
                 v["id_aspect1"], v["id_aspect2"], v["data1"], _grams(row.get("measure")),
                 *(v[f"data{i}"] for i in range(2, 8)),
                 "%02X%02X%02X" % (v["color_r"], v["color_g"], v["color_b"]), v["color_a"], more(2), more(3))


def _unreadable(row):
    """Not clearly a product of another type"""
    data = row.get("RFID_Data") if isinstance(row, dict) else None
    kind = _number(data, "id_type", 0xFF) if isinstance(data, dict) else None
    return kind is None or kind == FILAMENT


def _rows(rows, name, key="id"):
    if not isinstance(rows, list) or not rows or not all(isinstance(r, dict) and type(r.get(key)) is int for r in rows):
        raise ValueError(f"{name}: no list")
    return sorted(rows, key=lambda r: r[key])


def parse(src_dir, out_path, source):
    src = src_dir / "database"
    manifest = _load(src / "manifest.json")
    index = _load(src / "brands" / "index.json")
    try:
        hashes = {name: entry["sha256"] for name, entry in manifest["files"].items()}
        date = manifest["generatedAt"]
        if not isinstance(date, str) or index["sourceSha256"] != hashes["id_catalog.json"]:
            raise ValueError("manifest.json and brands/index.json do not match")
        tables = {name: _rows(_load(src / f"id_{name}.json", hashes[f"id_{name}.json"]), name)
                  for name in ("material", "aspect", "brand")}
        files = _rows(index["brands"], "brands/index.json", "id_brand")
    except (KeyError, TypeError, AttributeError) as e:
        raise ValueError(f"manifest.json: {e!r}") from None

    lines, out = [_line("tigertag", 1, date)], {}
    # Rows the program would leave out are left out
    for m in tables["material"]:
        best = m.get("recommended") if isinstance(m.get("recommended"), dict) else {}
        keys = (("nozzleTempMin", 0xFFFF), ("nozzleTempMax", 0xFFFF), ("dryTemp", 0xFF), ("dryTime", 0xFF),
                ("bedTempMin", 0xFF), ("bedTempMax", 0xFF))
        kind = _number(m, "product_type_id", 0xFF)
        if m["id"] > 0xFFFF or kind is None or not _text(m.get("label")):
            continue
        lines.append(_line("material", m["id"], kind, _text(m.get("label")), _text(m.get("material_type")),
                           *(_number(best, key, largest) or 0 for key, largest in keys)))
    for a in tables["aspect"]:
        colors = _number(a, "color_count", 5)
        if a["id"] > 0xFF or colors is None or not _text(a.get("label")):
            continue
        lines.append(_line("aspect", a["id"], colors, _text(a.get("label"))))
    for b in tables["brand"]:
        if b["id"] > 0xFFFF or not _text(b.get("name")):
            continue
        lines.append(_line("brand", b["id"], int(FILAMENT in (b.get("type_ids") or [])), _text(b.get("name"))))
    products = 0
    for f in files:
        if not re.fullmatch(r"[a-z0-9_-]+\.json", f["file"]):
            raise ValueError(f"brands/index.json: invalid name {f['file']!r}")
        rows = _load(src / "brands" / f["file"], f["sha256"])
        text = [line for line in map(_product, rows) if line]
        # Other fields than today: keep the products
        old = out_path / f"{f['id_brand']}.tsv"
        if not text and any(_unreadable(row) for row in rows) and old.is_file() and old.stat().st_size:
            raise ValueError(f"{f['file']}: no product can be read any more")
        out[f"{f['id_brand']}.tsv"] = "".join(text)
        products += len(text)
        lines.append(_line("file", f["id_brand"], len(text), f["bytes"], f["sha256"], f["file"]))
    if not products:
        raise ValueError("brands: no products, nothing written")
    out["index.tsv"] = "".join(lines)

    out_path.mkdir(parents=True, exist_ok=True)
    for old in out_path.glob("*.tsv"):
        if old.name not in out:
            old.unlink()
    for name, text in out.items():
        (out_path / name).write_text(text, encoding="utf-8", newline="\n")
    return {"brands": len(files), "products": products, "as of": date[:10]}
