"""OpenPrintTag (data/*.yaml) -> data/openprinttag.json.

Takes the field tables (meta, main, aux) and the lists (material class,
material type, tags, certifications, write protection) of the
specification, without deprecated entries.
"""
import json

FIELD_KEYS = ("key", "name", "type", "required", "max_length", "min", "max", "unit")
TYPES = {"int", "number", "string", "enum", "enum_array", "timestamp", "color_rgba", "color_lab",
         "uuid", "bool"}


def read_yaml(path):
    try:
        import yaml  # the other parsers run without PyYAML
    except ImportError:
        raise ValueError("PyYAML is missing (pip install pyyaml)") from None
    try:
        # libyaml is ten times faster
        return yaml.load(path.read_text(encoding="utf-8"), getattr(yaml, "CSafeLoader", yaml.SafeLoader))
    except (OSError, yaml.YAMLError) as e:
        raise ValueError(f"{path.name}: {e}") from None


def _items(src_dir, file, name_field, display_field):
    rows = read_yaml(src_dir / "data" / file)
    if not isinstance(rows, list) or not rows:
        raise ValueError(f"{file}: no list")
    out, seen = [], set()
    for row in rows:
        if not isinstance(row, dict) or row.get("deprecated"):
            continue
        key, name = row.get("key"), row.get(name_field)
        if not isinstance(key, int) or not isinstance(name, str) or key in seen:
            raise ValueError(f"{file}: invalid entry {row!r}")
        seen.add(key)
        item = {"key": key, "name": name}
        display = row.get(display_field)
        if isinstance(display, str) and display != name:
            item["display"] = display
        if isinstance(row.get("implies"), list):
            item["implies"] = [str(x) for x in row["implies"]]
        out.append(item)
    return out


def _fields(src_dir, file, enums):
    rows = read_yaml(src_dir / "data" / file)
    if not isinstance(rows, list) or not rows:
        raise ValueError(f"{file}: no list")
    fields, seen = [], set()
    for row in rows:
        key = row.get("key") if isinstance(row, dict) else None
        if not isinstance(key, int) or key in seen:
            raise ValueError(f"{file}: invalid entry {row!r}")
        seen.add(key)
        if row.get("deprecated"):
            continue
        if row.get("type") not in TYPES or not isinstance(row.get("name"), str):
            raise ValueError(f"{file}: unknown type in {row!r}")
        field = {k: row[k] for k in FIELD_KEYS if row.get(k) is not None}
        if "items_file" in row:
            enum = row["items_file"].removesuffix("_enum.yaml")
            enums.setdefault(enum, _items(src_dir, row["items_file"], row.get("name_field", "name"),
                                          row.get("display_name_field", "display_name")))
            field["enum"] = enum
        fields.append(field)
    return fields


def parse(src_dir, out_path, source):
    config = read_yaml(src_dir / "data" / "config_nfcv.yaml")
    if not isinstance(config, dict) or config.get("root") != "nfcv":
        raise ValueError("data/config_nfcv.yaml is missing or no NFC-V layout")
    enums, regions = {}, {}
    for region in ("meta", "main", "aux"):
        regions[region] = _fields(src_dir, config[f"{region}_fields"], enums)
    out = {
        "source": f"OpenPrintTag (https://github.com/{source['repo']}, "
                  f"{(source.get('commit') or '')[:7] or 'local copy'})",
        "updated": source.get("date", ""),
        "regions": regions,
        "enums": enums,
    }
    out_path.parent.mkdir(parents=True, exist_ok=True)
    out_path.write_text(json.dumps(out, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    return {"fields": sum(len(f) for f in regions.values()), "lists": len(enums)}
