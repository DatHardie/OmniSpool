"""SpoolmanDB (filaments/*.json) -> data/filament_db.json.

Reads the maker files directly instead of running the upstream script.
Takes maker, material, name (with {color_name} filled in), color code,
nozzle and bed temperature (range or single value), net weights with the
empty spool weight, diameters and density.
The program converts by the same rules: OscDataFilaments.cpp.
"""
import json


def _number(value):
    """Number or None; whole numbers as int."""
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        return None
    return int(value) if float(value).is_integer() else value


def _grams(value):
    """Whole grams."""
    w = _number(value)
    return int(w + 0.5) if w and w > 0 else None


def _degrees(value):
    """Whole degrees; 0 if missing."""
    return int(_number(value) or 0)


def _temp(fil, key="extruder_temp"):
    """[min, max] from <key>_range, else <key>; 0 counts as missing."""
    rng = fil.get(f"{key}_range")
    if isinstance(rng, list) and len(rng) == 2:
        low, high = sorted(map(_degrees, rng))
        if low > 0:
            return [low, high]
    t = _degrees(fil.get(key))
    return [t, t] if t > 0 else None


def _extras(fil):
    """Optional fields, only if present."""
    out = {}
    for name, key in (("temp", "extruder_temp"), ("bed_temp", "bed_temp")):
        temp = _temp(fil, key)
        if temp:
            out[name] = temp
    density = _number(fil.get("density"))
    if density and density > 0:
        out["density"] = density
    spools = {}
    for x in fil.get("weights") or []:
        w, s = _grams((x or {}).get("weight")), _number((x or {}).get("spool_weight"))
        if w and s is not None:
            # Same weight, other spool: disputed
            spools[str(w)] = s if spools.get(str(w), s) == s else None
    if spools:
        out["spool_weights"] = spools
    weights = sorted({w for w in (_grams((x or {}).get("weight")) for x in fil.get("weights") or []) if w})
    if weights:
        out["weights"] = weights
    diameters = sorted({d for d in map(_number, fil.get("diameters") or []) if d})
    if diameters:
        out["diameters"] = diameters
    return out


def _merge(entry, extras):
    """Same color in several blocks: merges the lists."""
    # Sources disagree: the value stays empty
    for key in ("temp", "bed_temp", "density"):
        conflict = f"{key}_conflict"
        if key in extras and not entry.get(conflict):
            if entry.get(key, extras[key]) != extras[key]:
                entry.pop(key)
                entry[conflict] = True
            else:
                entry[key] = extras[key]
    for key in ("weights", "diameters"):
        if key in extras:
            entry[key] = sorted(set(entry.get(key, [])) | set(extras[key]))
    if "spool_weights" in extras:
        spools = entry.setdefault("spool_weights", {})
        for w, s in extras["spool_weights"].items():
            if spools.get(w, s) != s:
                spools[w] = None  # sources disagree
            elif w not in spools:
                spools[w] = s


def _clean(entry):
    """Without conflict marks and disputed empty spools."""
    out = {k: v for k, v in entry.items() if not k.endswith("_conflict")}
    spools = {w: s for w, s in out.pop("spool_weights", {}).items() if s is not None}
    if spools:
        out["spool_weights"] = spools
    return out


def label(source, title="SpoolmanDB"):
    """Source label; without commit: local copy."""
    commit = source.get("commit") or ""
    return f"{title} (https://github.com/{source['repo']}, {commit[:7] or 'local copy'})"


def add(makers, maker, entry, variants, extras):
    """entry: name, material, hex; variants: products sold of it"""
    m = makers.setdefault(maker, {"materials": {}, "filaments": {}})
    m["materials"][entry["material"]] = m["materials"].get(entry["material"], 0) + variants
    _merge(m["filaments"].setdefault(tuple(entry.values()), entry), extras)


def write(out_path, makers, source, date):
    """The file of OpenSpool and OpenPrintTag; counts what is in it."""
    out = {
        "source": source,
        "updated": date,
        "manufacturers": [
            {
                "name": maker,
                "materials": sorted(d["materials"], key=lambda x: (-d["materials"][x], x.lower())),
                "colors": sorted((_clean(f) for f in d["filaments"].values()),
                                 key=lambda f: (f["material"].lower(), f["name"].lower(),
                                                f["hex"], f["material"], f["name"])),
            }
            for maker, d in sorted(makers.items(), key=lambda kv: kv[0].lower())
        ],
    }
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(out, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")
    colors = [c for m in out["manufacturers"] for c in m["colors"]]
    return {"manufacturers": len(makers), "colors": len(colors), "with temperature": sum("temp" in c for c in colors)}


def parse(src_dir, out_path, source):
    files = sorted((src_dir / "filaments").glob("*.json"))
    if not files:
        raise ValueError(f"no manufacturer files in {src_dir / 'filaments'}")

    makers = {}
    for path in files:
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except ValueError as e:
            raise ValueError(f"{path.name}: invalid JSON ({e})") from None
        if not isinstance(data, dict) or not isinstance(data.get("filaments"), list):
            raise ValueError(f"{path.name}: no list 'filaments'")
        maker = (data.get("manufacturer") or "Unknown").strip()
        for fil in data["filaments"]:
            material = (fil.get("material") or "Unknown").strip()
            variants = max(1, len(fil.get("weights") or [])) * max(1, len(fil.get("diameters") or []))
            extras = _extras(fil)
            for col in fil.get("colors", []):
                name = (fil.get("name") or "").replace("{color_name}", col.get("name") or "").strip()
                if not name:
                    continue
                hexes = col.get("hexes") or []
                hexcode = (col.get("hex") or (hexes[0] if hexes else "") or "").strip()
                add(makers, maker, {"name": name, "material": material, "hex": hexcode}, variants, extras)

    if not makers:
        raise ValueError(f"no colors in {src_dir / 'filaments'}")

    return {"files": len(files)} | write(out_path, makers, label(source), source.get("date", ""))
