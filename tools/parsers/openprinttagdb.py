"""OpenPrintTag database (data/**/*.yaml) -> data/openprinttag_db.json.

The same format as data/filament_db.json, so the program reads both with
the same code. Takes the materials of class FFF:
  brand      name in data/brands
  material   type; without it the abbreviation, else left out
  name       name, with the type in it ("ASA Jet Black")
  hex        color_rgba of the primary color, never a secondary one
  temp       min and max print temperature, only both together
  bed_temp   min and max bed temperature; min 0: not given
  weights, diameters, spool_weights   from data/material-packages and
             the containers they name

color_rgba with an alpha of FF becomes 6 digits. Others keep all 8: the
program does not put those on a tag, the user enters the color. The same
goes for a product listed twice with different colors: its hex stays empty.
The program converts by the same rules: OscDataFilaments.cpp.
"""
import re
import sys
from pathlib import Path

sys.path.append(str(Path(__file__).resolve().parent))
from openprinttag import read_yaml
from spoolmandb import _degrees, _extras, _number, add, label, write


def _rows(folder):
    """Records of all files, those of printing filament only."""
    rows = [read_yaml(path) for path in sorted(folder.rglob("*.yaml"))]
    return [r for r in rows if isinstance(r, dict) and r.get("class", "FFF") == "FFF"]


def _text(row, key):
    value = row.get(key)
    return value.strip() if isinstance(value, str) else ""


def _member(row, key):
    value = row.get(key)
    return value if isinstance(value, dict) else {}


def _hex(row):
    code = _text(_member(row, "primary_color"), "color_rgba").upper()
    if not re.fullmatch(r"#[0-9A-F]{6}([0-9A-F]{2})?", code):
        return ""
    return code[1:7] if code[7:] in ("", "FF") else code[1:]


def _values(properties, packages, empty):
    diameters = [_number(p.get("filament_diameter")) for p in packages]
    out = _extras({
        "density": properties.get("density"),
        "weights": [{"weight": p.get("nominal_netto_full_weight"),
                     "spool_weight": empty.get(_text(_member(p, "container"), "slug"))} for p in packages],
        # Older entries were in µm
        "diameters": [d for d in diameters if d and 0 < d < 10],
    })
    low, high = (_degrees(properties.get(f"{end}_print_temperature")) for end in ("min", "max"))
    if 0 < low <= high:
        out["temp"] = [low, high]
    low, high = (_degrees(properties.get(f"{end}_bed_temperature")) for end in ("min", "max"))
    if 0 <= low <= high and high:
        out["bed_temp"] = [low, high]
    return out


def parse(src_dir, out_path, source):
    data = Path(src_dir) / "data"
    brands = {_text(r, "slug"): _text(r, "name") for r in _rows(data / "brands")}
    empty = {_text(r, "slug"): _number(r.get("empty_weight")) for r in _rows(data / "material-containers")}
    packages = {}
    for r in _rows(data / "material-packages"):
        packages.setdefault(_text(_member(r, "material"), "slug"), []).append(r)

    products, colors, skipped = [], {}, 0
    for r in _rows(data / "materials"):
        brand = brands.get(_text(_member(r, "brand"), "slug"))
        name, material = _text(r, "name"), _text(r, "type") or _text(r, "abbreviation")
        if not brand or not name or not material:
            skipped += 1
            continue
        products.append((brand, name, material, r))
        colors.setdefault((brand, name, material), set()).add(_hex(r))
    makers = {}
    for brand, name, material, r in products:
        codes = colors[brand, name, material]
        sold = packages.get(_text(r, "slug"), [])
        add(makers, brand, {"name": name, "material": material, "hex": _hex(r) if len(codes) == 1 else ""},
            max(1, len(sold)), _values(_member(r, "properties"), sold, empty))
    if not makers:
        raise ValueError(f"no materials in {data}")
    return write(Path(out_path), makers, label(source, "OpenPrintTag database"), source.get("date", "")) | {
        "without brand, name or material": skipped}
