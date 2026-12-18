"""OpenPrintTag (data/*.yaml) -> data/openprinttag.json.

Takes the field tables (meta, main, aux) and the lists (material class,
material type, tags, certifications, write protection) of the
specification. Deprecated keys are kept as reserved.
"""
import json

FIELD_KEYS = ("key", "name", "type", "required", "max_length", "min", "max", "unit", "category")
TYPES = {"int", "number", "string", "enum", "enum_array", "timestamp", "color_rgba", "color_lab",
         "uuid", "bool"}


def _yaml(path):
    try:
        import yaml  # only this parser needs PyYAML
    except ImportError:
        raise ValueError("PyYAML fehlt (pip install pyyaml)") from None
    try:
        return yaml.safe_load(path.read_text(encoding="utf-8"))
    except (OSError, yaml.YAMLError) as e:
        raise ValueError(f"{path.name}: {e}") from None


def _items(src_dir, file, name_field, display_field):
    rows = _yaml(src_dir / "data" / file)
    if not isinstance(rows, list) or not rows:
        raise ValueError(f"{file}: keine Liste")
    out, seen = [], set()
    for row in rows:
        if not isinstance(row, dict) or row.get("deprecated"):
            continue
        key, name = row.get("key"), row.get(name_field)
        if not isinstance(key, int) or not isinstance(name, str) or key in seen:
            raise ValueError(f"{file}: ungueltiger Eintrag {row!r}")
        seen.add(key)
        item = {"key": key, "name": name}
        display = row.get(display_field)
        if isinstance(display, str) and display != name:
            item["display"] = display
        if isinstance(row.get("category"), str):
            item["category"] = row["category"]
        if isinstance(row.get("implies"), list):
            item["implies"] = [str(x) for x in row["implies"]]
        out.append(item)
    return out


def _fields(src_dir, file, enums):
    rows = _yaml(src_dir / "data" / file)
    if not isinstance(rows, list) or not rows:
        raise ValueError(f"{file}: keine Liste")
    fields, reserved, seen = [], [], set()
    for row in rows:
        key = row.get("key") if isinstance(row, dict) else None
        if not isinstance(key, int) or key in seen:
            raise ValueError(f"{file}: ungueltiger Eintrag {row!r}")
        seen.add(key)
        if row.get("deprecated"):
            reserved.append(key)
            continue
        if row.get("type") not in TYPES or not isinstance(row.get("name"), str):
            raise ValueError(f"{file}: unbekannter Typ in {row!r}")
        field = {k: row[k] for k in FIELD_KEYS if row.get(k) is not None}
        if "items_file" in row:
            enum = row["items_file"].removesuffix("_enum.yaml")
            enums.setdefault(enum, _items(src_dir, row["items_file"], row.get("name_field", "name"),
                                          row.get("display_name_field", "display_name")))
            field["enum"] = enum
        fields.append(field)
    return fields, sorted(reserved)


def parse(src_dir, out_path, source):
    config = _yaml(src_dir / "data" / "config_nfcv.yaml")
    if not isinstance(config, dict) or config.get("root") != "nfcv":
        raise ValueError("data/config_nfcv.yaml fehlt oder ist kein NFC-V-Aufbau")
    enums, regions, reserved = {}, {}, {}
    for region in ("meta", "main", "aux"):
        regions[region], reserved[region] = _fields(src_dir, config[f"{region}_fields"], enums)
    out = {
        "source": f"OpenPrintTag (https://github.com/{source['repo']}, "
                  f"{(source.get('commit') or '')[:7] or 'local copy'})",
        "updated": source.get("date", ""),
        "mime_type": config.get("mime_type"),
        "regions": regions,
        "reserved": reserved,
        "enums": enums,
    }
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(out, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    return {"Felder": sum(len(f) for f in regions.values()), "Listen": len(enums)}
