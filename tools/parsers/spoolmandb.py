"""SpoolmanDB (filaments/*.json) -> data/filament_db.json.

Liest die Herstellerdateien direkt, statt das Upstream-Skript
auszufuehren. Uebernommen werden Hersteller, Material, Name
(mit eingesetztem {color_name}), Farbcode, Duesentemperatur
(Bereich oder Einzelwert), Nettogewichte und Durchmesser.
"""
import json


def _number(value):
    """Zahl oder None; ganze Zahlen als int."""
    if isinstance(value, bool) or not isinstance(value, (int, float)):
        return None
    return int(value) if float(value).is_integer() else value


def _temp(fil):
    """[min, max] aus extruder_temp_range, sonst extruder_temp."""
    rng = fil.get("extruder_temp_range")
    if isinstance(rng, list) and len(rng) == 2 and None not in map(_number, rng):
        return sorted(int(t) for t in rng)
    t = _number(fil.get("extruder_temp"))
    return None if t is None else [int(t), int(t)]


def _extras(fil):
    """Optionale Felder, nur wenn vorhanden."""
    out = {}
    temp = _temp(fil)
    if temp:
        out["temp"] = temp
    weights = sorted({w for w in (_number((x or {}).get("weight")) for x in fil.get("weights") or []) if w})
    if weights:
        out["weights"] = weights
    diameters = sorted({d for d in map(_number, fil.get("diameters") or []) if d})
    if diameters:
        out["diameters"] = diameters
    return out


def _merge(entry, extras):
    """Gleiche Farbe in mehreren Bloecken: Listen vereinen."""
    # Widersprueche: Temperatur bleibt leer
    if "temp" in extras and not entry.get("temp_conflict"):
        if entry.get("temp", extras["temp"]) != extras["temp"]:
            entry.pop("temp")
            entry["temp_conflict"] = True
        else:
            entry["temp"] = extras["temp"]
    for key in ("weights", "diameters"):
        if key in extras:
            entry[key] = sorted(set(entry.get(key, [])) | set(extras[key]))


def label(source):
    """Quellenangabe; ohne Commit: lokale Kopie."""
    commit = source.get("commit") or ""
    return f"SpoolmanDB (https://github.com/{source['repo']}, {commit[:7] or 'local copy'})"


def parse(src_dir, out_path, source):
    files = sorted((src_dir / "filaments").glob("*.json"))
    if not files:
        raise ValueError(f"keine Herstellerdateien in {src_dir / 'filaments'}")

    makers = {}
    for path in files:
        try:
            data = json.loads(path.read_text(encoding="utf-8"))
        except ValueError as e:
            raise ValueError(f"{path.name}: ungueltiges JSON ({e})") from None
        if not isinstance(data, dict) or not isinstance(data.get("filaments"), list):
            raise ValueError(f"{path.name}: keine Liste 'filaments'")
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
                m = makers.setdefault(maker, {"materials": {}, "filaments": {}})
                m["materials"][material] = m["materials"].get(material, 0) + variants
                entry = m["filaments"].setdefault((name, material, hexcode),
                                                  {"name": name, "material": material, "hex": hexcode})
                _merge(entry, extras)

    if not makers:
        raise ValueError(f"keine Farben in {src_dir / 'filaments'}")

    out = {
        "source": label(source),
        "updated": source.get("date", ""),
        "manufacturers": [
            {
                "name": maker,
                "materials": sorted(d["materials"], key=lambda x: (-d["materials"][x], x.lower())),
                "colors": sorted(({k: v for k, v in f.items() if k != "temp_conflict"} for f in d["filaments"].values()),
                                 key=lambda f: (f["material"].lower(), f["name"].lower())),
            }
            for maker, d in sorted(makers.items(), key=lambda kv: kv[0].lower())
        ],
    }
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(out, ensure_ascii=False, separators=(",", ":")), encoding="utf-8")
    return {
        "Dateien": len(files),
        "Hersteller": len(out["manufacturers"]),
        "Farbeintraege": sum(len(m["colors"]) for m in out["manufacturers"]),
    }
