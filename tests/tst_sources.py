"""Data tools: parsers, update_sources.py, pack_data.py, data.yml."""
import hashlib
import importlib.util
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest
import zlib
from pathlib import Path
from unittest import mock

sys.dont_write_bytecode = True
ROOT = Path(__file__).resolve().parent.parent
PARSERS = ROOT / "tools" / "parsers"
SOURCE = {"repo": "x/y", "commit": "0" * 40, "date": "2026-01-01T02:03:04Z"}


def load(name, folder=PARSERS):
    spec = importlib.util.spec_from_file_location(name, folder / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class Base(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)


class Bambu(Base):
    def dump(self, uid, folder="PLA/PLA Basic/Black", name=None, card=None, blocks=64, **changed):
        """changed: b3="..." is block 3"""
        path = self.dir / "src" / folder / f"{name or uid}-dump.json"
        path.parent.mkdir(parents=True, exist_ok=True)
        content = {str(i): "0" * 32 for i in range(blocks)} | {"0": uid.ljust(32, "0")}
        content |= {key[1:]: value for key, value in changed.items()}
        path.write_text(json.dumps({"Card": {"UID": card or uid}, "blocks": content}))
        return path

    def parse(self, src="src", source=SOURCE):
        return load("bambu").parse(self.dir / src, self.dir / "out.bin", source)

    def pack(self):
        return load("bambu").read_pack(self.dir / "out.bin")

    def test_layout(self):
        self.dump("BB000002", "ABS/ABS-GF/Gr\u00fcn", b1="00112233445566778899aabbccddeeff")
        self.dump("00000001")
        self.assertEqual(self.parse(), {"dumps": 2, "new or changed": 2, "skipped": 0, "duplicate": 0, "removed": 0,
                                        "filaments and colors": 2})
        raw = (self.dir / "out.bin").read_bytes()
        index = b'{"materials":{"ABS":{"ABS-GF / Gr\\u00fcn":["BB000002"]},"PLA":{"PLA Basic / Black":["00000001"]}}}'
        self.assertEqual(raw[:28], b"OSBAMBU12026-01-01T02:03:04Z")
        self.assertEqual(raw[28:36], len(index).to_bytes(4, "little") + b"\2\0\0\0")
        self.assertEqual(raw[36:36 + len(index)], index)
        first, second = raw[36 + len(index):][:1024], raw[36 + len(index) + 1024:]
        self.assertEqual((first[:4], second[:4], len(second)), (b"\0\0\0\1", b"\xbb\0\0\2", 1024))
        self.assertEqual(second[16:32].hex(), "00112233445566778899aabbccddeeff")
        self.assertEqual(self.parse()["new or changed"], 0)
        self.assertEqual((self.dir / "out.bin").read_bytes(), raw)

    # Keys as in bambuPrimitives of tst_corelib
    def test_keys_that_follow_from_the_uid(self):
        bambu = load("bambu")
        a, b = (bambu.derive_keys(bytes.fromhex("000AF845"), info) for info in (b"RFID-A\0", b"RFID-B\0"))
        self.assertEqual((a[0].hex().upper(), a[15].hex().upper()), ("5CD3F9B4DAC7", "9F97F53CE15D"))
        self.assertEqual(bambu.derive_keys(bytes.fromhex("8C077C63"), b"RFID-B\0")[15].hex().upper(), "8E2458C8437B")
        rights, none, other = "87878769", "0" * 12, "A0A1A2A3A4A5"
        a, b = ([key.hex().upper() for key in keys] for keys in (a, b))
        trailers = {3: (a[0], b[0], none, none),
                    7: (other, b[1], other, none),  # each key on its own
                    11: (a[2], other, none, other),
                    15: (none, none, none, none),  # not known to the source
                    19: (a[5], b[5], a[5], b[5])}  # of another sector
        path = self.dump("000AF845", **{f"b{n}": t[0] + rights + t[1] for n, t in trailers.items()})
        self.parse()
        data = self.pack()[2]["000AF845"]
        for n, t in trailers.items():
            with self.subTest(n):
                self.assertEqual(data[n * 16:n * 16 + 16].hex().upper(), t[2] + rights + t[3])
        blocks = json.loads(path.read_text())["blocks"]
        raw = bytes.fromhex("".join(blocks[str(i)] for i in range(64)))
        full = bambu.with_derived(data)
        self.assertEqual(full, bambu.with_derived(raw))
        self.assertEqual(full[:48 + 192], raw[:48 + 192])
        self.assertEqual(full[240:256].hex().upper(), a[3] + rights + b[3])

    def test_removed_upstream(self):
        self.dump("11111111")
        path = self.dump("22222222")
        self.assertEqual(self.parse()["dumps"], 2)
        path.unlink()
        self.assertEqual(self.parse()["removed"], 1)
        self.assertEqual(list(self.pack()[2]), ["11111111"])

    def test_unreadable_upstream_keeps_collection(self):
        path = self.dump("11111111", name="hf-mf-11111111")
        self.dump("22222222")
        self.parse()
        before = (self.dir / "out.bin").read_bytes()
        good = path.read_text()
        for bad in ("{", good.replace('"0": "1111', '"0": "2111')):
            path.write_text(bad)
            with self.subTest(bad[:20]), self.assertRaisesRegex(ValueError, "11111111"):
                self.parse()
            self.assertEqual((self.dir / "out.bin").read_bytes(), before)
        # Never there: only skipped
        path.rename(path.with_name("hf-mf-33333333-dump.json"))
        self.assertEqual(self.parse()["skipped"], 1)

    def test_duplicates_case_and_hidden_folders(self):
        self.dump("aabbccdd")
        self.dump("AABBCCDD", "PLA/PLA Matte/Red")
        self.dump("55555555", ".git/PLA/Black")
        stats = self.parse()
        self.assertEqual((stats["dumps"], stats["duplicate"]), (1, 1))
        # First in sorted order
        self.assertEqual(self.pack()[1], {"materials": {"PLA": {"PLA Basic / Black": ["AABBCCDD"]}}})

    def test_unusable_dumps(self):
        self.dump("11111111")
        for bad in ({"card": "04112233445566"}, {"card": "11111112"}, {"card": "1111111G"}, {"card": 11111111},
                    {"blocks": 63}, {"b5": "g" * 32}, {"b5": "0" * 31}, {"b5": None}):
            self.dump("22222222", **bad)
            with self.subTest(bad):
                self.assertEqual(self.parse()["skipped"], 1)
                self.assertEqual(list(self.pack()[2]), ["11111111"])

    def test_nothing_found_keeps_collection(self):
        self.dump("11111111")
        self.parse()
        before = (self.dir / "out.bin").read_bytes()
        self.dir.joinpath("flat").mkdir()
        self.dir.joinpath("flat", "11111111-dump.json").write_text("{}")  # without the folder levels
        self.dump("33333333", "../broken/PLA/Basic/Red", blocks=63)
        for src in ("missing", "flat", "broken"):
            with self.subTest(src), self.assertRaises(ValueError):
                self.parse(src)
            self.assertEqual((self.dir / "out.bin").read_bytes(), before)
        with self.assertRaisesRegex(ValueError, "no full date"):
            self.parse(source=SOURCE | {"date": "2026-01-01"})
        self.assertEqual((self.dir / "out.bin").read_bytes(), before)

    def test_damaged_file_is_replaced(self):
        self.dump("11111111")
        self.parse()
        good = (self.dir / "out.bin").read_bytes()
        for bad in (b"", good[:20], good[:-1], good + b"0", b"X" + good[1:], good.replace(b'{"mat', b'["mat')):
            (self.dir / "out.bin").write_bytes(bad)
            with self.subTest(bad[:40]):
                self.assertIsNone(self.pack())
                self.assertEqual(self.parse()["new or changed"], 1)
                self.assertEqual((self.dir / "out.bin").read_bytes(), good)


class SpoolmanDb(Base):
    def write(self, data):
        path = self.dir / "src" / "filaments" / "acme.json"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps(data))

    def parse(self):
        return load("spoolmandb").parse(self.dir / "src", self.dir / "db.json", SOURCE)

    def test_valid_then_unusable(self):
        fil = {"name": "{color_name}", "material": "PLA", "weights": [{"weight": 1000}], "diameters": [1.75],
               "colors": [{"name": "Red", "hex": "FF0000"}]}
        self.write({"manufacturer": "Acme", "filaments": [fil]})
        self.assertEqual(self.parse()["colors"], 1)
        before = (self.dir / "db.json").read_text()
        renamed = {k: v for k, v in fil.items() if k != "colors"} | {"colours": fil["colors"]}
        for bad in ({"manufacturer": "Acme", "filament": [fil]}, {"manufacturer": "Acme", "filaments": []},
                    {"manufacturer": "Acme", "filaments": [renamed]}, [], {}):
            self.write(bad)
            with self.subTest(bad), self.assertRaises(ValueError):
                self.parse()
            self.assertEqual((self.dir / "db.json").read_text(), before)

    def test_invalid_json(self):
        self.write({})
        (self.dir / "src" / "filaments" / "acme.json").write_text("{")
        with self.assertRaisesRegex(ValueError, "acme.json: invalid JSON"):
            self.parse()

    def test_missing_names(self):
        self.write({"manufacturer": None, "filaments": [{"name": "{color_name}", "material": "", "colors": [
            {"name": "Red", "hex": "FF0000"}, {"name": "", "hex": "00FF00"}]}]})
        self.parse()
        made = json.loads((self.dir / "db.json").read_text())["manufacturers"]
        self.assertEqual(made, [{"name": "Unknown", "materials": ["Unknown"],
                                 "colors": [{"name": "Red", "material": "Unknown", "hex": "FF0000"}]}])

    def test_several_color_codes(self):
        for color, want in (({"hexes": ["112233", "445566"]}, "112233"), ({"hex": "AABBCC", "hexes": ["112233"]}, "AABBCC"),
                            ({"hexes": []}, ""), ({}, "")):
            with self.subTest(color):
                self.assertEqual(self.colors({"colors": [{"name": "Two"} | color]})[0]["hex"], want)

    def colors(self, *blocks):
        base = {"name": "Basic {color_name}", "material": "PLA", "colors": [{"name": "Black", "hex": "000000"}]}
        self.write({"manufacturer": "Acme", "filaments": [base | b for b in blocks]})
        self.parse()
        return json.loads((self.dir / "db.json").read_text())["manufacturers"][0]["colors"]

    # Same data as filamentDbMaterialOrder in tst_mainwindow
    def test_material_order(self):
        def block(material, name, *weights):
            return {"name": name, "material": material, "weights": [{"weight": w} for w in weights],
                    "diameters": [1.75], "colors": [{"name": "Red" if name else "", "hex": "FF0000"}]}
        self.write({"manufacturer": "Acme", "filaments": [
            block("ABS", "{color_name}", 1000), block("ABS", "", 250, 500, 750, 1000),
            block("PETG", "{color_name}", 500, 1000), block("asa", "{color_name}", 500, 1000),
            block("PLA", "{color_name}", 250, 500, 1000)]})
        self.parse()
        made = json.loads((self.dir / "db.json").read_text())["manufacturers"][0]
        self.assertEqual(made["materials"], ["PLA", "asa", "PETG", "ABS"])

    def test_whole_maker_files(self):
        vectors = Path(__file__).resolve().parent / "spoolmandb"
        load("spoolmandb").parse(vectors / "source", self.dir / "db.json", SOURCE)
        made = json.loads((self.dir / "db.json").read_text(encoding="utf-8"))["manufacturers"]
        self.assertEqual(made, json.loads((vectors / "expected.json").read_text(encoding="utf-8")))

    def test_same_color_in_several_blocks(self):
        small = {"weights": [{"weight": 250}], "diameters": [2.85], "extruder_temp": 230}
        big = {"weights": [{"weight": 1000}], "diameters": [1.75], "extruder_temp": 210}
        merged = self.colors(big, small)
        self.assertEqual(len(merged), 1)
        self.assertEqual(merged[0]["weights"], [250, 1000])
        self.assertEqual(merged[0]["diameters"], [1.75, 2.85])
        self.assertNotIn("temp", merged[0])  # sources disagree
        same = self.colors(big, small | {"extruder_temp": 210}, {"weights": [{"weight": 1000}]})
        self.assertEqual(same[0]["temp"], [210, 210])
        self.assertEqual(same[0]["weights"], [250, 1000])
        ranged = self.colors(big | {"extruder_temp_range": [200, 220]}, small | {"extruder_temp_range": [220, 200]})
        self.assertEqual(ranged[0]["temp"], [200, 220])

    def test_density_bed_and_spool(self):
        one = {"weights": [{"weight": 1000, "spool_weight": 230}, {"weight": 250}], "density": 1.24,
               "bed_temp": 60}
        got = self.colors(one)[0]
        self.assertEqual(got["density"], 1.24)
        self.assertEqual(got["bed_temp"], [60, 60])
        self.assertEqual(got["spool_weights"], {"1000": 230})
        ranged = self.colors(one | {"bed_temp_range": [65, 55]})[0]
        self.assertEqual(ranged["bed_temp"], [55, 65])
        # 0 bounds count as missing
        self.assertEqual(self.colors(one | {"bed_temp_range": [0, 65]})[0]["bed_temp"], [60, 60])
        self.assertNotIn("bed_temp", self.colors({"bed_temp_range": [0, 65], "bed_temp": 0})[0])
        self.assertNotIn("temp", self.colors({"extruder_temp_range": [0, 220]})[0])
        # Same weight, two spool types: disputed
        two = {"weights": [{"weight": 1000, "spool_weight": 127}, {"weight": 1000, "spool_weight": 100},
                           {"weight": 250, "spool_weight": 168.7}]}
        self.assertEqual(self.colors(two)[0]["spool_weights"], {"250": 168.7})
        # Net weight in whole grams
        frac = self.colors({"weights": [{"weight": 1000.5, "spool_weight": 200}]})[0]
        self.assertEqual((frac["weights"], frac["spool_weights"]), ([1001], {"1001": 200}))
        # Disagreeing blocks leave the value out
        other = {"weights": [{"weight": 1000, "spool_weight": 180}], "density": 1.27, "bed_temp": 70}
        merged = self.colors(one, other)[0]
        for key in ("density", "bed_temp", "spool_weights", "density_conflict"):
            self.assertNotIn(key, merged)
        for bad in ({"density": 0}, {"density": "1.2"}, {"bed_temp": True},
                    {"weights": [{"weight": 1000, "spool_weight": "x"}]}):
            got = self.colors(bad)[0]
            for key in ("density", "bed_temp", "spool_weights"):
                self.assertNotIn(key, got, bad)


class TigerTag(Base):
    """tests/tigertag: tst_tigertagdb holds the program to the same files."""

    VECTORS = Path(__file__).resolve().parent / "tigertag"

    def setUp(self):
        super().setUp()
        shutil.copytree(self.VECTORS / "source", self.dir / "src")

    def parse(self):
        return load("tigertag").parse(self.dir / "src", self.dir / "out", SOURCE)

    def written(self):
        return {p.name: p.read_bytes() for p in (self.dir / "out").iterdir()}

    def test_valid(self):
        self.assertEqual(self.parse(), {"brands": 2, "products": 11, "as of": "2026-01-02"})
        self.assertEqual(self.written(), {p.name: p.read_bytes() for p in (self.VECTORS / "expected").iterdir()})
        # A brand the source dropped goes away
        (self.dir / "out" / "9.tsv").write_text("old")
        self.parse()
        self.assertNotIn("9.tsv", self.written())

    def test_unusable(self):
        self.parse()
        before = self.written()
        for name, old, new in (("manifest.json", "generatedAt", "other"), ("manifest.json", "{", "["),
                               ("brands/index.json", 'sourceSha256": "', 'sourceSha256": "0'),
                               ("brands/index.json", "id_acme.json", "../id_acme.json"),
                               ("id_material.json", "PLA+", "PLA-"), ("brands/id_acme.json", "Black", "Blank")):
            path = self.dir / "src" / "database" / name
            good = path.read_text(encoding="utf-8")
            path.write_text(good.replace(old, new), encoding="utf-8", newline="\n")
            with self.subTest(name, new=new), self.assertRaises(ValueError):
                self.parse()
            self.assertEqual(self.written(), before)
            path.write_text(good, encoding="utf-8", newline="\n")


    def change(self, name, old, new):
        """Edits a file and its checksum in the list that names it."""
        import hashlib
        base = self.dir / "src" / "database"
        path = base / name
        was = path.read_bytes()
        now = was.replace(old.encode(), new.encode())
        self.assertNotEqual(was, now)
        path.write_bytes(now)
        lists = base / ("brands/index.json" if name.startswith("brands/") else "manifest.json")
        text = lists.read_text(encoding="utf-8")
        lists.write_text(text.replace(hashlib.sha256(was).hexdigest(), hashlib.sha256(now).hexdigest()),
                         encoding="utf-8", newline="\n")

    def test_rows_the_program_leaves_out(self):
        self.parse()
        good = self.written()["index.tsv"].decode()
        self.change("id_aspect.json", '"color_count": 3', '"color_count": 6')
        self.change("id_brand.json", '"name": "Beta"', '"name": " "')
        self.change("id_material.json", '"product_type_id": 142', '"product_type_id": 256')
        self.parse()
        now = self.written()["index.tsv"].decode().splitlines()
        kept = {tuple(line.split("\t")[:2]) for line in now}
        self.assertNotIn(("aspect", "24"), kept)
        self.assertNotIn(("brand", "2"), kept)
        self.assertIn(("brand", "1"), kept)
        self.assertNotIn("256", [line.split("\t")[2] for line in now if line.startswith("material\t")])
        self.assertLess(len(now), len(good.splitlines()) - 2)

    def test_brand_without_readable_products(self):
        self.parse()
        before = self.written()
        self.assertTrue(before["1.tsv"])
        self.change("brands/id_acme.json", '"id_material"', '"id_matter"')
        with self.assertRaises(ValueError):
            self.parse()
        self.assertEqual(self.written(), before)


FULL_DATE = r"^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$"


def has_yaml():
    return importlib.util.find_spec("yaml") is not None


class WithoutYaml(Base):
    def test_told(self):
        with mock.patch.dict(sys.modules, {"yaml": None}), self.assertRaisesRegex(ValueError, "PyYAML is missing"):
            load("openprinttag").parse(self.dir / "src", self.dir / "opt.json", SOURCE)


@unittest.skipUnless(has_yaml(), "needs PyYAML")
class OpenPrintTag(Base):
    """Field tables of the specification, laid out as in prusa3d/OpenPrintTag."""

    def write(self, name, text):
        path = self.dir / "src" / "data" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text, encoding="utf-8")

    def valid(self):
        self.write("config_nfcv.yaml", "mime_type: application/vnd.openprinttag\nroot: nfcv\n"
                   "meta_fields: meta_fields.yaml\nmain_fields: main_fields.yaml\naux_fields: aux_fields.yaml\n")
        self.write("meta_fields.yaml", "- key: 2\n  name: aux_region_offset\n  type: int\n")
        self.write("main_fields.yaml",
                   "- key: 8\n  name: material_class\n  type: enum\n  required: true\n"
                   "  items_file: material_class_enum.yaml\n  display_name_field: description\n"
                   "- key: 12\n  deprecated: true\n"
                   "- key: 28\n  name: tags\n  type: enum_array\n  max_length: 16\n  items_file: tags_enum.yaml\n"
                   "- key: 30\n  name: filament_diameter\n  type: number\n  min: 0.1\n  max: 1000\n")
        self.write("aux_fields.yaml", "- key: 0\n  name: consumed_weight\n  type: number\n  unit: g\n")
        self.write("material_class_enum.yaml", "- key: 0\n  name: FFF\n  description: Filament\n")
        self.write("tags_enum.yaml", "- key: 0\n  name: glitter\n  display_name: Glitter\n"
                   "- key: 1\n  name: old\n  deprecated: true\n"
                   "- key: 2\n  name: dual\n  implies: [glitter]\n")

    def parse(self):
        return load("openprinttag").parse(self.dir / "src", self.dir / "opt.json", SOURCE)

    def test_valid(self):
        self.valid()
        self.assertEqual(self.parse(), {"fields": 5, "lists": 2})
        out = json.loads((self.dir / "opt.json").read_text())
        self.assertEqual([f["key"] for f in out["regions"]["main"]], [8, 28, 30])  # 12 is deprecated
        self.assertEqual(out["regions"]["main"][0],
                         {"key": 8, "name": "material_class", "type": "enum", "required": True,
                          "enum": "material_class"})
        self.assertEqual(out["regions"]["main"][2]["min"], 0.1)
        self.assertEqual(out["enums"]["material_class"], [{"key": 0, "name": "FFF", "display": "Filament"}])
        self.assertEqual([t["name"] for t in out["enums"]["tags"]], ["glitter", "dual"])
        self.assertEqual(out["enums"]["tags"][1]["implies"], ["glitter"])

    def test_name_field(self):
        self.valid()
        self.write("aux_fields.yaml", "- key: 0\n  name: kind\n  type: enum\n  items_file: kind_enum.yaml\n"
                   "  name_field: short\n")
        self.write("kind_enum.yaml", "- key: 1\n  name: Long name\n  short: LN\n")
        self.parse()
        self.assertEqual(json.loads((self.dir / "opt.json").read_text())["enums"]["kind"], [{"key": 1, "name": "LN"}])
        self.write("kind_enum.yaml", "- key: 1\n  name: Long name\n")
        self.assertRaises(ValueError, self.parse)

    def test_unusable(self):
        bad = {"config_nfcv.yaml": "root: none\n", "main_fields.yaml": "- key: 8\n  name: x\n  type: blob\n",
               "meta_fields.yaml": "- key: 2\n  name: a\n  type: int\n- key: 2\n  name: b\n  type: int\n",
               "tags_enum.yaml": "- key: x\n  name: glitter\n",
               "material_class_enum.yaml": "- key: 0\n  name: FFF\n- key: 0\n  name: SLA\n", "aux_fields.yaml": "[: kaputt"}
        for name, text in bad.items():
            self.valid()
            self.write(name, text)
            with self.subTest(name), self.assertRaises(ValueError):
                self.parse()


@unittest.skipUnless(has_yaml(), "needs PyYAML")
class OpenPrintTagDb(Base):
    """Records laid out as in OpenPrintTag/openprinttag-database."""

    def write(self, name, row):
        path = self.dir / "src" / "data" / f"{name}.yaml"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(row if isinstance(row, str) else json.dumps(row), encoding="utf-8")

    def material(self, slug="acme-pla-red", **changed):
        row = {"slug": slug, "brand": {"slug": "acme"}, "name": "PLA Red", "class": "FFF", "type": "PLA",
               "abbreviation": "PLA", "primary_color": {"color_rgba": "#ff0000ff"}}
        self.write(f"materials/acme/{slug}", {k: v for k, v in (row | changed).items() if v is not None})

    def package(self, slug, weight=1000, material="acme-pla-red", **changed):
        self.write(f"material-packages/acme/{slug}", {"slug": slug, "class": "FFF", "material": {"slug": material},
                                                      "nominal_netto_full_weight": weight} | changed)

    def setUp(self):
        super().setUp()
        self.write("brands/acme", "slug: acme\nname: Acm\u00e9 \n")
        self.write("material-containers/spool", {"slug": "spool", "class": "FFF", "empty_weight": 45.5})
        self.write("material-containers/other", {"slug": "other", "class": "FFF", "empty_weight": 200})
        self.write("material-containers/unknown", {"slug": "unknown", "class": "FFF"})

    def parse(self):
        return load("openprinttagdb").parse(self.dir / "src", self.dir / "db.json", SOURCE)

    def color(self, **changed):
        self.material(**changed)
        self.parse()
        makers = json.loads((self.dir / "db.json").read_text(encoding="utf-8"))["manufacturers"]
        self.assertEqual((len(makers), len(makers[0]["colors"])), (1, 1))
        return makers[0]["colors"][0]

    def test_valid(self):
        self.material(properties={"density": 1.24, "min_print_temperature": 205, "max_print_temperature": 225,
                                  "min_bed_temperature": 40, "max_bed_temperature": 60})
        self.material("acme-petg", type="PETG", name=" PETG ", primary_color=None,
                      secondary_colors=[{"color_rgba": "#00ff00ff"}])
        self.material("acme-resin", **{"class": "SLA"})
        self.package("one", container={"slug": "spool"}, filament_diameter=1.75)
        self.package("two", 250, filament_diameter=2.85)
        self.package("three", 5000, **{"class": "SLA"})
        self.assertEqual(self.parse(), {"manufacturers": 1, "colors": 2, "with temperature": 1,
                                        "without brand, name or material": 0})
        text = (self.dir / "db.json").read_text(encoding="utf-8")
        # The program looks in the first 512 bytes
        self.assertTrue(text.startswith('{"source":"OpenPrintTag database (https://github.com/x/y, 0000000)",'
                                        '"updated":"2026-01-01T02:03:04Z","manufacturers":['))
        self.assertEqual(json.loads(text)["manufacturers"], [{
            "name": "Acm\u00e9", "materials": ["PLA", "PETG"], "colors": [
                {"name": "PETG", "material": "PETG", "hex": ""},
                {"name": "PLA Red", "material": "PLA", "hex": "FF0000", "density": 1.24, "weights": [250, 1000],
                 "diameters": [1.75, 2.85], "temp": [205, 225], "bed_temp": [40, 60],
                 "spool_weights": {"1000": 45.5}}]}])

    def test_material_type(self):
        self.assertEqual(self.color(type=None, abbreviation="PA")["material"], "PA")
        self.material("acme-other")
        for bad in ({"type": None, "abbreviation": ""}, {"name": " "}, {"name": 5}, {"brand": {"slug": "none"}},
                    {"brand": "acme"}):
            self.material(**bad)
            with self.subTest(bad):
                stats = self.parse()
                self.assertEqual((stats["colors"], stats["without brand, name or material"]), (1, 1))

    def test_colors(self):
        for code, want in (("#292824ff", "292824"), ("#292824", "292824"), ("#ABCDEF80", "ABCDEF80"),
                           ("#00000000", "00000000"), ("292824ff", ""), ("#29282", ""), ("#gg2824ff", ""), (5, "")):
            with self.subTest(code):
                self.assertEqual(self.color(primary_color={"color_rgba": code})["hex"], want)
        self.assertEqual(self.color(primary_color="#292824ff")["hex"], "")

    def test_same_product_twice(self):
        self.material("acme-pla-red-2", primary_color={"color_rgba": "#fe0000ff"}, properties={"density": 1.25})
        got = self.color(properties={"density": 1.25})
        self.assertEqual((got["hex"], got["density"]), ("", 1.25))  # which one is right?
        self.material("acme-pla-red-2", primary_color=None)
        self.assertEqual(self.color()["hex"], "")
        self.material("acme-pla-red-2")
        self.assertEqual(self.color()["hex"], "FF0000")

    def test_temperatures(self):
        for low, high, nozzle, bed in ((200, 220, [200, 220], [200, 220]), (60, 60, [60, 60], [60, 60]),
                                       (None, 110, None, [0, 110]), (0, 60, None, [0, 60]), (60, None, None, None),
                                       (0, 0, None, None), (360, 290, None, None), ("200", "220", None, None),
                                       (True, 220, None, [0, 220]), (-5, 60, None, None)):
            with self.subTest((low, high)):
                got = self.color(properties={
                    f"{end}_{kind}_temperature": value for end, value in (("min", low), ("max", high))
                    for kind in ("print", "bed") if value is not None})
                self.assertEqual((got.get("temp"), got.get("bed_temp")), (nozzle, bed))
        self.assertEqual(self.color(properties="none").keys(), {"name", "material", "hex"})

    def test_packages(self):
        for bad in ({"weight": 0}, {"weight": "1000"}, {"material": "acme-none"}, {"filament_diameter": 1750},
                    {"filament_diameter": 0}, {"filament_diameter": "1.75"}):
            self.package("one", **bad)
            with self.subTest(bad):
                got = self.color()
                self.assertNotIn("diameters", got)
                self.assertEqual(got.get("weights"), [1000] if "filament_diameter" in bad else None)
        # Unknown spool: says nothing against the other
        self.package("one", container={"slug": "spool"})
        self.package("two", container={"slug": "unknown"})
        self.package("three", container={"slug": "none"})
        self.assertEqual(self.color()["spool_weights"], {"1000": 45.5})
        self.package("three", container={"slug": "other"})
        self.assertNotIn("spool_weights", self.color())

    def test_same_material_twice(self):
        self.material(properties={"density": 1.24, "min_print_temperature": 200, "max_print_temperature": 220})
        self.material("acme-again", properties={"density": 1.3, "min_print_temperature": 200,
                                                "max_print_temperature": 220})
        self.package("one")
        self.package("two", 500, "acme-again")
        self.assertEqual(self.parse()["colors"], 1)
        got = json.loads((self.dir / "db.json").read_text(encoding="utf-8"))["manufacturers"][0]["colors"][0]
        self.assertEqual((got["weights"], got["temp"], got.get("density")), ([500, 1000], [200, 220], None))

    def test_unusable(self):
        self.material()
        self.parse()
        before = (self.dir / "db.json").read_bytes()
        self.write("materials/acme/bad", "[: kaputt")
        with self.assertRaisesRegex(ValueError, "bad.yaml"):
            self.parse()
        (self.dir / "src" / "data" / "materials" / "acme" / "bad.yaml").unlink()
        self.write("materials/acme/bad", "- a list\n")
        self.assertEqual(self.parse()["colors"], 1)
        self.material(**{"class": "SLA"})
        with self.assertRaisesRegex(ValueError, "no materials"):
            self.parse()
        self.assertEqual((self.dir / "db.json").read_bytes(), before)


class UpdateSources(Base):
    """update_sources.py offline: stand-ins for download and parser."""

    def setUp(self):
        super().setUp()
        self.us = load("update_sources", PARSERS.parent)
        self.us.ROOT, self.us.SOURCES = self.dir, self.dir / "sources.json"
        src = {"repo": "x/y", "ref": "main", "commit": "a" * 40, "date": "2026-01-01T02:03:04Z", "parser": "p"}
        self.us.SOURCES.write_text(json.dumps({"one": src | {"output": "one.json"},
                                               "two": src | {"output": "two.json"}}))
        self.us.latest_commit = lambda repo, ref: ("b" * 40, "2026-02-02T03:04:05Z")
        self.us.fetch = lambda name, src: self.dir / name
        self.seen = []

        def parse(src_dir, out, source):
            if src_dir.name == "two" and source["commit"] == "b" * 40:
                raise ValueError("kaputt")
            self.seen.append((source["commit"], source["date"]))
            out.write_text(json.dumps(source))
            return {}

        self.us.load_parser = lambda name: type("P", (), {"parse": staticmethod(parse)})

    def test_bump_stops_at_failed_source(self):
        with self.assertRaises(ValueError):
            self.us.main(["--bump"])
        pinned = json.loads(self.us.SOURCES.read_text())
        self.assertEqual(json.loads((self.dir / "one.json").read_text())["commit"], "b" * 40)
        self.assertEqual(pinned["one"]["commit"], "b" * 40)  # matches one.json
        self.assertEqual(pinned["one"]["date"], "2026-02-02T03:04:05Z")
        self.assertEqual(pinned["two"]["commit"], "a" * 40)

    def test_local_copy_not_labelled_as_commit(self):
        self.us.main(["--only", "one", "--source-dir", f"one={self.dir / 'local'}"])
        self.assertEqual(self.seen[0][0], "")
        self.assertNotEqual(self.seen[0][1], "2026-01-01T02:03:04Z")
        self.assertRegex(self.seen[0][1], FULL_DATE)
        self.assertEqual(json.loads(self.us.SOURCES.read_text())["one"]["commit"], "a" * 40)
        self.us.main(["--only", "one"])
        self.assertEqual(self.seen[1], ("a" * 40, "2026-01-01T02:03:04Z"))
        label = load("spoolmandb").label({"repo": "x/y", "commit": ""})
        self.assertIn("local copy", label)
        self.assertIn("0000000", load("spoolmandb").label(SOURCE))

    def test_newest_commit_with_time(self):
        import contextlib
        import io
        us = load("update_sources", PARSERS.parent)
        reply = {"sha": "c" * 40, "commit": {"author": {"date": "2026-01-01T00:00:00Z"},
                                             "committer": {"date": "2026-02-02T03:04:05Z"}}}
        us.http_get = lambda url: contextlib.closing(io.BytesIO(json.dumps(reply).encode()))
        self.assertEqual(us.latest_commit("x/y", "main"), ("c" * 40, "2026-02-02T03:04:05Z"))

    def test_parser_sees_the_old_file(self):
        (self.dir / "one.json").write_text("old")
        seen = []

        def parse(src_dir, out, source):
            seen.append(out.read_text())
            out.write_text("new")
            return {}

        self.us.load_parser = lambda name: type("P", (), {"parse": staticmethod(parse)})
        self.us.main(["--only", "one"])
        self.assertEqual((seen, (self.dir / "one.json").read_text()), (["old"], "new"))

    def test_stopped_while_writing(self):
        """Ctrl+C in a parser: the file or folder is the old one."""
        self.us.main(["--only", "one"])
        folder = self.dir / "data"
        folder.mkdir()
        (folder / "a.tsv").write_text("old")
        pinned = json.loads(self.us.SOURCES.read_text())
        pinned["two"]["output"] = "data"
        self.us.SOURCES.write_text(json.dumps(pinned))
        before = (self.dir / "one.json").read_text()

        def parse(src_dir, out, source):
            if src_dir.name == "one":
                out.write_text("{")
            else:
                (out / "a.tsv").unlink(missing_ok=True)
                (out / "b.tsv").write_text("half")
            if stops:
                raise KeyboardInterrupt
            return {}

        self.us.load_parser = lambda name: type("P", (), {"parse": staticmethod(parse)})
        names = sorted(p.name for p in self.dir.iterdir())
        for stops in (True, False):
            for name in ("one", "two"):
                with self.subTest(name, stops=stops):
                    if stops:
                        self.assertRaises(KeyboardInterrupt, self.us.main, ["--only", name])
                    else:
                        self.us.main(["--only", name])
                    self.assertEqual(sorted(p.name for p in self.dir.iterdir()), names)
            self.assertEqual((self.dir / "one.json").read_text(), before if stops else "{")
            self.assertEqual([p.name for p in folder.iterdir()], ["a.tsv" if stops else "b.tsv"])
        # Killed between the two renames
        folder.rename(self.dir / "data.old")
        stops = True
        self.assertRaises(KeyboardInterrupt, self.us.main, ["--only", "two"])
        self.assertEqual([p.name for p in folder.iterdir()], ["b.tsv"])

    def test_token_only_for_the_api(self):
        for token, url, want in (("secret", self.us.API + "/repos/x/y", "Bearer secret"),
                                 ("secret", "https://codeload.github.com/x/y", None), ("", self.us.API + "/repos/x/y", None)):
            with self.subTest(url, token=token), mock.patch.dict(os.environ, GITHUB_TOKEN=token), \
                    mock.patch.object(self.us.urllib.request, "urlopen") as urlopen:
                self.us.http_get(url)
                self.assertEqual(urlopen.call_args.args[0].get_header("Authorization"), want)

    def test_wrong_calls(self):
        import contextlib
        import io
        for args in (["--only", "three"], ["--source-dir", "one"], ["--source-dir", "three=x"]):
            with self.subTest(args), contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
                self.us.main(args)
        # The commit names a folder that is deleted
        pinned = json.loads(self.us.SOURCES.read_text())
        pinned["one"]["commit"] = "../../x"
        self.us.SOURCES.write_text(json.dumps(pinned))
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit):
            self.us.main(["--only", "one"])
        self.assertEqual(self.seen, [])

    def test_fetch_extensions(self):
        import contextlib
        import io
        import tarfile
        packed = io.BytesIO()
        with tarfile.open(fileobj=packed, mode="w:gz") as tar:
            for name in ("y-sha/a.json", "y-sha/data/b.yaml", "y-sha/c.txt"):
                info = tarfile.TarInfo(name)
                info.size = 2
                tar.addfile(info, io.BytesIO(b"{}"))
        self.us = load("update_sources", PARSERS.parent)  # real fetch, no network
        self.us.CACHE = self.dir / "cache"
        self.us.http_get = lambda url: contextlib.closing(io.BytesIO(packed.getvalue()))
        src = {"repo": "x/y", "commit": "c" * 40}
        files = lambda d: sorted(str(p.relative_to(d)) for p in d.rglob("*") if p.is_file())
        self.assertEqual(files(self.us.fetch("plain", src)), [".complete", "a.json"])
        self.assertEqual(files(self.us.fetch("yaml", src | {"extensions": [".yaml"]})),
                         [".complete", "data/b.yaml"])
        # Loaded once
        self.us.http_get = None
        self.assertEqual(files(self.us.fetch("plain", src)), [".complete", "a.json"])


class Projects(Base):
    """tests/projects/expected, which tst_databases compares, too."""
    def test_expected(self):
        projects = ROOT / "tests" / "projects"
        for parser, folder, repo, file in (
                ("spoolmandb", "spoolmandb", "Donkie/SpoolmanDB", "filament_db.json"),
                ("openprinttagdb", "openprinttagdb", "OpenPrintTag/openprinttag-database", "openprinttag_db.json"),
                ("bambu", "bambu", "queengooborg/Bambu-Lab-RFID-Library", "bambu_dumps.bin")):
            with self.subTest(parser):
                load(parser).parse(projects / folder, self.dir / file, {
                    "repo": repo, "commit": "0123456789abcdef0123456789abcdef01234567", "date": "2026-01-02T03:04:05Z"})
                self.assertEqual((self.dir / file).read_bytes(), (projects / "expected" / file).read_bytes())


class PackData(Base):
    """pack_data.py: what osc::database::Update loads."""

    def setUp(self):
        super().setUp()
        self.pack_data = load("pack_data", PARSERS.parent)
        self.data = self.dir / "data"
        self.data.mkdir()
        self.fill("2026-01-01T00:00:00Z", "one", b"dumps")

    def fill(self, date, names, dumps, colors=({"name": "Red", "hex": "FF0000", "temp": [200, 220]},) * 10):
        makers = [{"name": names, "materials": ["PLA"], "colors": colors}]
        for file in ("filament_db.json", "openprinttag_db.json"):
            (self.data / file).write_text(json.dumps({"source": date, "updated": date, "manufacturers": makers}))
        (self.data / "bambu_dumps.bin").write_bytes(b"OSBAMBU1" + date.encode() + struct.pack("<II", 2, len(dumps)) + dumps)
        PackData.fill_tigertag(self, date, names)

    def fill_tigertag(self, date, series, products=10, weight=1000, nozzle=190, filament=1):
        """Two brands; checksums of the source change with the date."""
        folder = self.data / "tigertag"
        folder.mkdir(exist_ok=True)
        lines = [f"{i}\t{series}\tRed\tA{i}\t100\t104\t0\t56\t{weight}\t190\t240\t50\t8\t45\t55\tFF0000\t255\t"
                 "\t\n" for i in range(1, products + 1)]
        (folder / "7.tsv").write_text("".join(lines), encoding="utf-8", newline="\n")
        (folder / "12.tsv").write_text(lines[0], encoding="utf-8", newline="\n")
        size, sha256 = sum(date.encode()), hashlib.sha256(date.encode()).hexdigest()
        (folder / "index.tsv").write_text(
            f"tigertag\t1\t{date}\nmaterial\t100\t142\tPLA\tPLA\t{nozzle}\t240\t50\t8\t45\t55\n"
            f"aspect\t104\t1\tBasic\nbrand\t7\t{filament}\tAcme\nbrand\t12\t1\tGr\u00fcn\n"
            f"file\t7\t{products}\t{size}\t{sha256}\ta.json\nfile\t12\t1\t{size}\t{sha256}\tb.json\n",
            encoding="utf-8", newline="\n")

    def pack(self, name, previous=None):
        index = self.pack_data.pack(self.data, self.dir / name, previous and self.dir / previous)
        self.assertEqual(index, json.loads((self.dir / name / "index.json").read_text()))
        return index

    def files(self, name):
        return {p.name: p.read_bytes() for p in (self.dir / name).iterdir()}

    def test_packages(self):
        index = self.pack("new")
        self.assertEqual(list(index), ["openspool", "openprinttag", "tigertag", "bambu"])
        for name, entry in index.items():
            raw = self.pack_data.read(self.data, name)
            packed = self.files("new")[entry["file"]]
            with self.subTest(name):
                self.assertEqual(zlib.decompress(packed), raw)
                sha256 = hashlib.sha256(raw).hexdigest()
                self.assertEqual(entry, {"file": f"{name}-{sha256[:12]}.z", "date": "2026-01-01T00:00:00Z",
                                         "packed": len(packed), "size": len(raw), "sha256": sha256})
                self.assertRegex(entry["file"], r"^[a-z0-9_.-]+$")
        self.assertEqual(len(self.files("new")), 7)
        license = (ROOT / "data/GPL-3.0.txt").read_bytes()
        self.assertEqual((self.dir / "new" / "GPL-3.0.txt").read_bytes(), license)
        self.assertLess((self.dir / "new" / "index.json").stat().st_size, 16 * 1024)
        readme = self.files("new")["README.md"].decode()
        for text in ("Copyright (c) 2024 Donkie", "Copyright 2025 PRUSA RESEARCH A.S.", "/TigerTag-RFID-Guide)",
                     "[CC0 1.0]", "GNU General Public License v3.0"):
            self.assertIn(text, readme)
        self.pack("again")
        self.assertEqual(self.files("again"), self.files("new"))

    def test_unchanged_data_keeps_file_and_date(self):
        old = self.pack("old")
        self.fill("2026-02-02T00:00:00Z", "one", b"dumps")  # only a newer commit
        self.assertEqual(self.pack("new", "old"), old)
        self.assertEqual(self.files("new"), self.files("old"))

    def test_changed_data(self):
        old = self.pack("one")
        self.fill("2026-02-02T00:00:00Z", "one", b"more dumps")
        new = self.pack("two", "one")
        for name in ("openspool", "openprinttag", "tigertag"):
            self.assertEqual(new[name], old[name])
        self.assertEqual(new["bambu"]["date"], "2026-02-02T00:00:00Z")
        # The old one stays for one round
        self.assertEqual(self.files("one").keys() - self.files("two").keys(), set())
        self.assertEqual(self.files("two").keys() - self.files("one").keys(), {new["bambu"]["file"]})
        self.fill("2026-03-03T00:00:00Z", "two", b"more dumps")
        self.pack("three", "two")
        self.assertNotIn(old["bambu"]["file"], self.files("three"))
        self.assertIn(old["openspool"]["file"], self.files("three"))
        self.assertEqual(len(self.files("three")), 10)

    def test_changed_data_of_the_same_commit(self):
        # Program and display load only newer dates
        old = self.pack("one")
        for date in ("2026-01-01T00:00:00Z", "2025-12-31T23:59:59Z"):
            with self.subTest(date):
                self.fill(date, "two", b"other")
                new = self.pack("two", "one")
                for name, entry in new.items():
                    raw = zlib.decompress((self.dir / "two" / entry["file"]).read_bytes())
                    self.assertEqual(entry["date"], "2026-01-01T00:00:01Z")
                    self.assertEqual(entry["sha256"], hashlib.sha256(raw).hexdigest())
                    before = self.pack_data.read(self.data, name)
                    self.assertEqual(self.pack_data.split(name, raw), (entry["date"], self.pack_data.split(name, before)[1]))
                    if name == "tigertag":  # all of its dates
                        self.assertEqual(raw, before.replace(date.encode(), entry["date"].encode()))
                self.assertEqual(self.pack("three", "two"), new)
        self.assertNotEqual(old, new)

    def test_lost_data(self):
        full = {"name": "Red", "hex": "FF0000", "temp": [200, 220]}
        old = self.pack("one")
        for colors, dumps, want in (
                ([full] * 9, b"dump", {"bambu": ["dumps: 5 -> 4"]}),
                ([full] * 8, b"dumps", dict.fromkeys(("openspool", "openprinttag"), [
                    "name: 10 -> 8", "hex: 10 -> 8", "temp: 10 -> 8", "colors: 10 -> 8"])),
                ([full] * 8 + [full | {"temp": []}] * 2, b"dumps", dict.fromkeys(("openspool", "openprinttag"),
                                                                                 ["temp: 10 -> 8"])),
                ([full] * 11, b"more dumps", {})):
            self.fill("2026-02-02T00:00:00Z", "one", dumps, colors)
            with self.subTest(want):
                kept = {}
                index = self.pack_data.pack(self.data, self.dir / "two", self.dir / "one", kept)
                self.assertEqual(kept, want)
                for name in index:
                    same = name in want or name == "tigertag" or (name == "bambu" and dumps == b"dumps")
                    self.assertEqual(index[name] == old[name], same)
                self.assertNotIn(old["bambu"], [self.pack("three", "one")["bambu"]] if dumps != b"dumps" else [])

    def test_tigertag_layout(self):
        """The files tst_tigertagdb holds the program to."""
        folder = TigerTag.VECTORS / "expected"
        files = {name: (folder / name).read_bytes() for name in ("1.tsv", "2.tsv", "index.tsv")}
        shutil.rmtree(self.data / "tigertag")
        shutil.copytree(folder, self.data / "tigertag")
        entry = self.pack("new")["tigertag"]
        raw = zlib.decompress(self.files("new")[entry["file"]])
        self.assertEqual(raw, b"OSTIGER12026-01-02T03:04:05Z" + b"".join(
            f"{name}\t{len(content)}\n".encode() + content for name, content in files.items()))
        self.assertEqual(entry["date"], "2026-01-02T03:04:05Z")
        self.assertEqual(self.pack_data.unbundle(raw), files)

    def test_tigertag_order(self):
        (self.data / "tigertag" / "12.tsv").write_text("")  # a brand without products
        files = self.pack_data.unbundle(self.pack_data.read(self.data, "tigertag"))
        self.assertEqual((list(files), files["12.tsv"]), (["7.tsv", "12.tsv", "index.tsv"], b""))

    def test_tigertag_changes(self):
        old = self.pack("one")["tigertag"]
        date = "2026-02-02T00:00:00Z"
        self.fill_tigertag(date, "one")  # only other checksums
        self.assertEqual(self.pack("two", "one")["tigertag"], old)
        for changed in ({"series": "two"}, {"products": 11}, {"weight": 750}, {"nozzle": 200}):
            self.fill_tigertag(date, **{"series": "one"} | changed)
            with self.subTest(changed):
                new = self.pack("two", "one")
                self.assertEqual(new["tigertag"]["date"], date)
                self.assertEqual(new["bambu"], self.pack("one")["bambu"])
            self.fill_tigertag("2026-01-01T00:00:00Z", "one")
            self.assertEqual(self.pack("one")["tigertag"], old)

    def test_tigertag_lost_data(self):
        old = self.pack("one")["tigertag"]
        for changed, want in (
                ({"products": 8}, "products: 11 -> 9"), ({"weight": 0}, "product weight: 11 -> 0"),
                ({"nozzle": 0}, "material nozzle min: 1 -> 0"), ({"filament": 0}, "brand filament: 2 -> 1"),
                ({"products": 9}, None)):
            self.fill_tigertag("2026-02-02T00:00:00Z", "one", **changed)
            with self.subTest(changed):
                kept = {}
                index = self.pack_data.pack(self.data, self.dir / "two", self.dir / "one", kept)
                self.assertEqual(list(kept), ["tigertag"] if want else [])
                self.assertEqual(index["tigertag"] == old, bool(want))
                if want:
                    self.assertIn(want, kept["tigertag"])
                    self.assertNotEqual(self.pack("three", "one")["tigertag"], old)  # --fewer

    def test_tigertag_joins_an_older_branch(self):
        old = self.pack("one")
        entry = old.pop("tigertag")
        (self.dir / "one" / entry["file"]).unlink()
        (self.dir / "one" / "index.json").write_text(json.dumps(old))
        self.assertEqual(self.pack("two", "one"), old | {"tigertag": entry})

    def test_tigertag_unusable(self):
        folder = self.data / "tigertag"
        index = (folder / "index.tsv").read_text(encoding="utf-8")
        date = "2026-01-01T00:00:00Z"
        for name, content, error in (
                ("9.tsv", "", "does not fit"), ("notes.tsv", "", "does not fit"),
                ("index.tsv", index.replace("file\t12", "file\t13"), "does not fit"),
                ("index.tsv", index.replace("file\t12", "file\t../12"), "invalid literal"),
                ("index.tsv", index.replace(date, "2026-01-01"), "no full date"),
                ("index.tsv", index.replace(date, "2026-01-01T00:00:00.123Z"), "no full date"),
                ("index.tsv", index.split("\n", 1)[1], "no full date"), ("index.tsv", "", "does not fit")):
            self.fill("2026-01-01T00:00:00Z", "one", b"dumps")
            (folder / name).write_text(content, encoding="utf-8", newline="\n")
            with self.subTest(name, content=content[:40]), self.assertRaisesRegex(ValueError, error):
                self.pack("new")
            if name != "index.tsv":
                (folder / name).unlink()
        # In the index, but no name to store
        self.fill("2026-01-01T00:00:00Z", "one", b"dumps")
        (folder / "123456.tsv").write_text("")
        (folder / "index.tsv").write_text(index + "file\t123456\t0\t1\t0\tc.json\n", encoding="utf-8", newline="\n")
        with self.assertRaisesRegex(ValueError, "does not fit"):
            self.pack("new")
        (folder / "index.tsv").unlink()
        self.assertRaises(FileNotFoundError, self.pack, "new")
        # The programs read 16 bits
        (folder / "123456.tsv").unlink()
        for number, good in ((65535, True), (65536, False)):
            self.fill("2026-01-01T00:00:00Z", "one", b"dumps")
            (folder / f"{number}.tsv").write_text("")
            (folder / "index.tsv").write_text(index + f"file\t{number}\t0\t1\t0\tc.json\n", encoding="utf-8", newline="\n")
            with self.subTest(number=number):
                if good:
                    self.pack("other")
                else:
                    self.assertRaisesRegex(ValueError, "does not fit", self.pack, "new")
            (folder / f"{number}.tsv").unlink()
        self.assertFalse((self.dir / "new" / "index.json").exists())

    def test_previous_files_missing_or_damaged(self):
        good = self.pack("old")
        packed = self.dir / "old" / good["bambu"]["file"]
        for damage in (packed.unlink, lambda: packed.write_bytes(b"x"), lambda: packed.write_bytes(zlib.compress(b"x"))):
            damage()
            self.assertEqual(self.pack("new", "old"), good)
            raw = zlib.decompress((self.dir / "new" / good["bambu"]["file"]).read_bytes())
            self.assertEqual(raw, (self.data / "bambu_dumps.bin").read_bytes())
        (self.dir / "empty").mkdir()
        self.assertEqual(self.pack("new", "empty"), good)

    def test_no_full_date(self):
        for date in ("2026-01-01", "", "2026-01-01T00:00:00+01:00"):
            self.fill(date.ljust(20), "one", b"dumps")
            with self.subTest(date), self.assertRaisesRegex(ValueError, "no full date"):
                self.pack("new")

    def test_same_names_as_the_program(self):
        core = (ROOT / "firmware/libraries/OmniSpoolCore/src/OscDatabase.cpp").read_text(encoding="utf-8")
        for name, file in self.pack_data.FILES.items():
            self.assertRegex(core, rf'{{"{name}", "[^"]+", "{re.escape(file)}"}}')


@unittest.skipUnless(has_yaml(), "needs PyYAML")
class Workflow(Base):
    """.github/workflows/data.yml, run in a small repository."""

    def steps(self):
        import yaml
        flow = yaml.safe_load((ROOT / ".github/workflows/data.yml").read_text(encoding="utf-8"))
        self.assertEqual(flow["permissions"], {"contents": "write"})
        self.assertIn("workflow_dispatch", flow[True])  # YAML 1.1 reads "on" so
        steps = flow["jobs"]["data"]["steps"]
        self.assertFalse([step for step in steps if "uses" in step])
        return {step["name"]: step["run"] for step in steps}

    def test_calls(self):
        script = self.steps()["Load the newest data"]
        us = load("update_sources", PARSERS.parent)
        us.latest_commit = mock.Mock(side_effect=KeyboardInterrupt)
        with self.assertRaises(KeyboardInterrupt):
            us.main(script.split()[2:])
        us.latest_commit.assert_called_once()
        named = {a for a, before in zip(script.split()[1:], script.split()) if before == "--only"}
        self.assertEqual(named, {"spoolmandb", "openprinttagdb", "tigertag", "bambu"})

    @unittest.skipUnless(sys.platform == "linux" and shutil.which("git"), "needs Linux and Git")
    def test_publishes_only_changes(self):
        steps = self.steps()
        env = {"PATH": os.environ["PATH"], "HOME": str(self.dir), "GIT_CONFIG_NOSYSTEM": "1", "LC_ALL": "C",
               "GITHUB_SERVER_URL": f"file://{self.dir}", "GITHUB_REPOSITORY": "x/y", "GITHUB_TOKEN": "none"}

        def run(script, cwd, **more):
            done = subprocess.run(["bash", "-e", "-c", script], cwd=cwd, env=env | more, capture_output=True, text=True)
            self.assertEqual(done.returncode, 0, done.stdout + done.stderr)
            return done.stdout.strip()

        remote, work = self.dir / "x" / "y.git", self.dir / "main"
        for name in ("tools/pack_data.py", "firmware/images/licenses/SpoolmanDB.txt",
                     "firmware/images/licenses/OpenPrintTag.txt", "data/GPL-3.0.txt", ".gitattributes"):
            (work / name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(ROOT / name, work / name)
        fill = PackData.fill
        self.data = work / "data"
        fill(self, "2026-01-01T00:00:00Z", "one", b"dumps")
        run(f"git init -q --object-format=sha256 -b main . && git add . && git -c user.name=x -c user.email=x@y commit -qm x"
            f" && git clone -q --bare . {remote}", work)

        last = steps["Fail if data lost too much"]

        def day(number, *data, fails=False, fewer=""):
            """What the branch holds after the run."""
            base = self.dir / f"day{number}"
            (base / "work").mkdir(parents=True)
            more = {"RUNNER_TEMP": str(base), "GIT_COMMITTER_DATE": data[0]}
            run(steps["Get the repository"], base / "work", **more)
            self.data = base / "work" / "data"
            fill(self, *data)
            run(steps["Pack it"], base / "work", **more, FEWER=fewer)
            run(steps["Publish it"], base / "work", **more)
            run(f"! ({last})" if fails else last, base / "work", **more)
            index = json.loads(run("git show data:index.json", remote))
            for entry in index.values():
                size = int(run(f"git cat-file -s data:{entry['file']}", remote))
                self.assertEqual(size, entry["packed"])
            self.assertEqual(run("git rev-list --count data", remote), "1")
            return run("git rev-parse data", remote), set(run("git ls-tree --name-only data", remote).split())

        first = day(1, "2026-01-01T00:00:00Z", "one", b"dumps")
        self.assertEqual((len(first[0]), len(first[1])), (64, 7))
        self.assertEqual(day(2, "2026-02-02T00:00:00Z", "one", b"dumps"), first)
        third = day(3, "2026-03-03T00:00:00Z", "one", b"more dumps")
        self.assertNotEqual(third[0], first[0])
        self.assertEqual((first[1] - third[1], len(third[1])), (set(), 8))
        # Filaments are published, the dumps stay
        fourth = day(4, "2026-04-04T00:00:00Z", "two", b"few", fails=True, fewer="false")
        index = json.loads(run("git show data:index.json", remote))
        self.assertEqual([e["date"][:7] for e in index.values()], ["2026-04", "2026-04", "2026-04", "2026-03"])
        self.assertNotEqual(fourth[0], third[0])
        day(5, "2026-04-04T00:00:00Z", "two", b"few", fewer="true")
        self.assertEqual(json.loads(run("git show data:index.json", remote))["bambu"]["date"][:7], "2026-04")
        self.assertEqual(run("git rev-list --count main", remote), "1")


class Shipped(unittest.TestCase):
    """data/ comes from the commits data/sources.json names."""

    DATA = ROOT / "data"

    def setUp(self):
        self.pinned = json.loads((self.DATA / "sources.json").read_text(encoding="utf-8"))

    def test_labels_name_the_pinned_commit(self):
        for name, file in (("spoolmandb", "filament_db.json"), ("openprinttag", "openprinttag.json"),
                           ("openprinttagdb", "openprinttag_db.json")):
            made = json.loads((self.DATA / file).read_text(encoding="utf-8"))
            with self.subTest(name):
                self.assertIn(self.pinned[name]["commit"][:7], made["source"])
                self.assertEqual(made["updated"], self.pinned[name]["date"])

    def test_full_dates(self):
        for name, source in self.pinned.items():
            with self.subTest(name):
                self.assertRegex(source["date"], FULL_DATE)

    def test_bambu_dumps(self):
        date, index, dumps = load("bambu").read_pack(self.DATA / "bambu_dumps.bin")
        self.assertEqual(date, self.pinned["bambu"]["date"])
        self.assertEqual(list(dumps), sorted(dumps))
        named = [uid for colors in index["materials"].values() for uids in colors.values() for uid in uids]
        self.assertEqual(sorted(named), list(dumps))


if __name__ == "__main__":
    unittest.main()
