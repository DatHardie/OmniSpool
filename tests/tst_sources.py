"""Parsers in tools/parsers: valid and unusable sources."""
import importlib.util
import json
import os
import shutil
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.dont_write_bytecode = True
PARSERS = Path(__file__).resolve().parent.parent / "tools" / "parsers"
SOURCE = {"repo": "x/y", "commit": "0" * 40, "date": "2026-01-01"}


def load(name):
    spec = importlib.util.spec_from_file_location(name, PARSERS / f"{name}.py")
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


class Base(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)


class Bambu(Base):
    def dump(self, name, folder="PLA/PLA Basic/Black", blocks=64):
        uid = name.removeprefix("hf-mf-")
        path = self.dir / "src" / folder / f"{name}-dump.json"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps({"Card": {"UID": uid}, "blocks": {str(i): "0" * 32 for i in range(blocks)}}))

    def parse(self, src="src"):
        return load("bambu").parse(self.dir / src, self.dir / "out", SOURCE)

    def files(self):
        return {p.name: p.read_text() for p in (self.dir / "out").glob("*.json")}

    def test_removed_upstream(self):
        self.dump("11111111")
        self.dump("22222222")
        self.assertEqual(self.parse()["dumps"], 2)
        next((self.dir / "src").rglob("22222222-dump.json")).unlink()
        self.assertEqual(self.parse()["removed"], 1)
        self.assertEqual(set(self.files()), {"11111111.json", "index.json"})

    def test_unreadable_upstream_keeps_collection(self):
        self.dump("hf-mf-11111111")
        self.dump("22222222")
        self.parse()
        before = self.files()
        self.assertIn("11111111.json", before)
        path = next((self.dir / "src").rglob("hf-mf-11111111-dump.json"))
        path.write_text("{")
        with self.assertRaises(ValueError):
            self.parse()
        self.assertEqual(self.files(), before)
        # Never there: only skipped
        path.rename(path.with_name("hf-mf-33333333-dump.json"))
        self.assertEqual(self.parse()["skipped"], 1)

    def test_duplicates_case_and_hidden_folders(self):
        self.dump("aabbccdd")
        self.dump("AABBCCDD", "PLA/PLA Matte/Red")
        self.dump("55555555", ".git/PLA/Black")
        stats = self.parse()
        self.assertEqual((stats["dumps"], stats["duplicate"]), (1, 1))
        self.assertEqual(set(self.files()), {"AABBCCDD.json", "index.json"})
        index = json.loads(self.files()["index.json"])
        self.assertEqual(index["meta"]["AABBCCDD"]["name"], "PLA Basic")  # first in sorted order

    def test_blocks_in_lower_case(self):
        self.dump("11111111")
        path = next((self.dir / "src").rglob("11111111-dump.json"))
        for digit, kept in (("a", "A"), ("g", None)):
            path.write_text(json.dumps({"Card": {"UID": "11111111"}, "blocks": {str(i): digit * 32 for i in range(64)}}))
            with self.subTest(digit):
                if kept:
                    self.parse()
                    self.assertEqual(json.loads(self.files()["11111111.json"])["blocks"], [kept * 32] * 64)
                else:
                    self.assertRaises(ValueError, self.parse)

    def test_nothing_found_keeps_collection(self):
        self.dump("11111111")
        self.parse()
        before = self.files()
        self.dir.joinpath("flat").mkdir()
        self.dir.joinpath("flat", "11111111-dump.json").write_text("{}")  # without the folder levels
        self.dump("33333333", "../broken/PLA/Basic/Red", blocks=63)
        for src in ("missing", "flat", "broken"):
            with self.subTest(src), self.assertRaises(ValueError):
                self.parse(src)
            self.assertEqual(self.files(), before)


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

    # tst_filamentcolors compares the app's refresh with it
    def test_same_result_as_the_app(self):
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
        # 0 bounds count as missing, like the app
        self.assertEqual(self.colors(one | {"bed_temp_range": [0, 65]})[0]["bed_temp"], [60, 60])
        self.assertNotIn("bed_temp", self.colors({"bed_temp_range": [0, 65], "bed_temp": 0})[0])
        self.assertNotIn("temp", self.colors({"extruder_temp_range": [0, 220]})[0])
        # Same weight, two spool types: disputed
        two = {"weights": [{"weight": 1000, "spool_weight": 127}, {"weight": 1000, "spool_weight": 100},
                           {"weight": 250, "spool_weight": 168.7}]}
        self.assertEqual(self.colors(two)[0]["spool_weights"], {"250": 168.7})
        # Net weight in whole grams, like the app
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


class UpdateSources(Base):
    """update_sources.py offline: stand-ins for download and parser."""

    def setUp(self):
        super().setUp()
        spec = importlib.util.spec_from_file_location("update_sources", PARSERS.parent / "update_sources.py")
        self.us = importlib.util.module_from_spec(spec)
        spec.loader.exec_module(self.us)
        self.us.ROOT, self.us.SOURCES = self.dir, self.dir / "sources.json"
        src = {"repo": "x/y", "ref": "main", "commit": "a" * 40, "date": "2026-01-01", "parser": "p"}
        self.us.SOURCES.write_text(json.dumps({"one": src | {"output": "one.json"},
                                               "two": src | {"output": "two.json"}}))
        self.us.latest_commit = lambda repo, ref: ("b" * 40, "2026-02-02")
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
        self.assertEqual(pinned["two"]["commit"], "a" * 40)

    def test_local_copy_not_labelled_as_commit(self):
        self.us.main(["--only", "one", "--source-dir", f"one={self.dir / 'local'}"])
        self.assertEqual(self.seen[0][0], "")
        self.assertNotEqual(self.seen[0][1], "2026-01-01")
        self.assertEqual(json.loads(self.us.SOURCES.read_text())["one"]["commit"], "a" * 40)
        self.us.main(["--only", "one"])
        self.assertEqual(self.seen[1], ("a" * 40, "2026-01-01"))
        label = load("spoolmandb").label({"repo": "x/y", "commit": ""})
        self.assertIn("local copy", label)
        self.assertIn("0000000", load("spoolmandb").label(SOURCE))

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
        spec = importlib.util.spec_from_file_location("us2", PARSERS.parent / "update_sources.py")
        self.us = importlib.util.module_from_spec(spec)  # real fetch, no network
        spec.loader.exec_module(self.us)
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


class Shipped(unittest.TestCase):
    """data/ comes from the commits data/sources.json names."""

    def test_labels_name_the_pinned_commit(self):
        data = PARSERS.parent.parent / "data"
        pinned = json.loads((data / "sources.json").read_text(encoding="utf-8"))
        for name, file in (("spoolmandb", "filament_db.json"), ("openprinttag", "openprinttag.json")):
            made = json.loads((data / file).read_text(encoding="utf-8"))
            with self.subTest(name):
                self.assertIn(pinned[name]["commit"][:7], made["source"])
                self.assertEqual(made["updated"], pinned[name]["date"])


if __name__ == "__main__":
    unittest.main()
