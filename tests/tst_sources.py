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


if __name__ == "__main__":
    unittest.main()
