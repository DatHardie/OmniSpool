"""Parser in tools/parsers: gueltige und unbrauchbare Quellen."""
import importlib.util
import json
import sys
import tempfile
import unittest
from pathlib import Path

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
    def dump(self, uid, folder="PLA/PLA Basic/Black", blocks=64):
        path = self.dir / "src" / folder / f"{uid}-dump.json"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(json.dumps({"Card": {"UID": uid}, "blocks": {str(i): "0" * 32 for i in range(blocks)}}))

    def parse(self, src="src"):
        return load("bambu").parse(self.dir / src, self.dir / "out", SOURCE)

    def files(self):
        return {p.name: p.read_text() for p in (self.dir / "out").glob("*.json")}

    def test_removed_upstream(self):
        self.dump("11111111")
        self.dump("22222222")
        self.assertEqual(self.parse()["Dumps"], 2)
        next((self.dir / "src").rglob("22222222-dump.json")).unlink()
        self.assertEqual(self.parse()["entfernt"], 1)
        self.assertEqual(set(self.files()), {"11111111.json", "index.json"})

    def test_nothing_found_keeps_collection(self):
        self.dump("11111111")
        self.parse()
        before = self.files()
        self.dir.joinpath("flat").mkdir()
        self.dir.joinpath("flat", "11111111-dump.json").write_text("{}")  # ohne Ordnerebenen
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
        self.assertEqual(self.parse()["Farbeintraege"], 1)
        before = (self.dir / "db.json").read_text()
        renamed = {k: v for k, v in fil.items() if k != "colors"} | {"colours": fil["colors"]}
        for bad in ({"manufacturer": "Acme", "filament": [fil]}, {"manufacturer": "Acme", "filaments": []},
                    {"manufacturer": "Acme", "filaments": [renamed]}, [], {}):
            self.write(bad)
            with self.subTest(bad), self.assertRaises(ValueError):
                self.parse()
            self.assertEqual((self.dir / "db.json").read_text(), before)

    def colors(self, *blocks):
        base = {"name": "Basic {color_name}", "material": "PLA", "colors": [{"name": "Black", "hex": "000000"}]}
        self.write({"manufacturer": "Acme", "filaments": [base | b for b in blocks]})
        self.parse()
        return json.loads((self.dir / "db.json").read_text())["manufacturers"][0]["colors"]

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


class UpdateSources(Base):
    """update_sources.py ohne Netz: Laden und Parser ersetzt."""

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


if __name__ == "__main__":
    unittest.main()
