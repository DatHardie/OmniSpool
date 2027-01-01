"""Data tools: the OpenPrintTag parser and update_sources.py."""
import importlib.util
import json
import os
import sys
import tempfile
import unittest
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

    def parse(self, source=SOURCE):
        return load("openprinttag").parse(self.dir / "src", self.dir / "opt.json", source)

    def test_label(self):
        self.valid()
        for commit, label in (("0" * 40, "0000000"), ("", "local copy")):
            self.parse(SOURCE | {"commit": commit})
            self.assertEqual(json.loads((self.dir / "opt.json").read_text())["source"],
                             f"OpenPrintTag (https://github.com/x/y, {label})")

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
        self.us = load("update_sources", PARSERS.parent)
        self.us.ROOT, self.us.SOURCES = self.dir, self.dir / "sources.json"
        src = {"repo": "x/y", "ref": "main", "commit": "a" * 40, "date": "2026-01-01T02:03:04Z", "parser": "p"}
        self.us.SOURCES.write_text(json.dumps({"loaded": {k: v for k, v in src.items() if k != "parser"},
                                               "one": src | {"output": "one.json"}, "two": src | {"output": "two.json"}}))
        self.us.latest_commit = lambda repo, ref: ("b" * 40, "2026-02-02T03:04:05Z")
        self.us.fetch = lambda name, src: self.assertIn("parser", src) or self.dir / name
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
        for name in ("loaded", "one"):  # matches one.json
            self.assertEqual((pinned[name]["commit"], pinned[name]["date"]), ("b" * 40, "2026-02-02T03:04:05Z"))
        self.assertEqual(pinned["two"]["commit"], "a" * 40)

    def test_loaded_by_the_build(self):
        """Only its commit moves."""
        before = self.us.SOURCES.read_text()
        self.us.main(["--only", "loaded"])
        self.assertEqual(self.us.SOURCES.read_text(), before)
        self.us.main(["--only", "loaded", "--bump"])
        pinned = json.loads(self.us.SOURCES.read_text())
        self.assertEqual({name: src["commit"][0] for name, src in pinned.items()}, {"loaded": "b", "one": "a", "two": "a"})
        self.assertEqual((self.seen, [p.name for p in self.dir.iterdir()]), ([], ["sources.json"]))

    def test_local_copy_not_labelled_as_commit(self):
        self.us.main(["--only", "one", "--source-dir", f"one={self.dir / 'local'}"])
        self.assertEqual(self.seen[0][0], "")
        self.assertNotEqual(self.seen[0][1], "2026-01-01T02:03:04Z")
        self.assertRegex(self.seen[0][1], FULL_DATE)
        self.assertEqual(json.loads(self.us.SOURCES.read_text())["one"]["commit"], "a" * 40)
        self.us.main(["--only", "one"])
        self.assertEqual(self.seen[1], ("a" * 40, "2026-01-01T02:03:04Z"))

    def test_newest_commit_with_time(self):
        import contextlib
        import io
        us = load("update_sources", PARSERS.parent)
        reply = {"sha": "c" * 40, "commit": {"author": {"date": "2026-01-01T00:00:00Z"},
                                             "committer": {"date": "2026-02-02T03:04:05Z"}}}
        us.http_get = lambda url: contextlib.closing(io.BytesIO(json.dumps(reply).encode()))
        self.assertEqual(us.latest_commit("x/y", "main"), ("c" * 40, "2026-02-02T03:04:05Z"))

    def test_stopped_while_writing(self):
        """Ctrl+C in a parser: the file is the old one."""
        self.us.main(["--only", "one"])
        before = (self.dir / "one.json").read_text()

        def parse(src_dir, out, source):
            out.write_text("{")
            raise KeyboardInterrupt

        self.us.load_parser = lambda name: type("P", (), {"parse": staticmethod(parse)})
        self.assertRaises(KeyboardInterrupt, self.us.main, ["--only", "one"])
        self.assertEqual((self.dir / "one.json").read_text(), before)
        self.assertEqual(sorted(p.name for p in self.dir.iterdir()), ["one.json", "sources.json"])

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
        for args in (["--only", "three"], ["--source-dir", "one"], ["--source-dir", "three=x"],
                     ["--source-dir", "loaded=x"]):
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
        files = lambda d: sorted(p.relative_to(d).as_posix() for p in d.rglob("*") if p.is_file())
        self.assertEqual(files(self.us.fetch("both", src | {"extensions": [".json", ".yaml"]})),
                         [".complete", "a.json", "data/b.yaml"])
        yaml = src | {"extensions": [".yaml"]}
        self.assertEqual(files(self.us.fetch("yaml", yaml)), [".complete", "data/b.yaml"])
        # Loaded once
        self.us.http_get = None
        self.assertEqual(files(self.us.fetch("yaml", yaml)), [".complete", "data/b.yaml"])


class Shipped(unittest.TestCase):
    """data/sources.json, and what is made from it."""

    def setUp(self):
        self.pinned = json.loads((ROOT / "data" / "sources.json").read_text(encoding="utf-8"))

    def test_label_names_the_pinned_commit(self):
        made = json.loads((ROOT / "data" / "openprinttag.json").read_text(encoding="utf-8"))
        self.assertIn(self.pinned["openprinttag"]["commit"][:7], made["source"])
        self.assertEqual(made["updated"], self.pinned["openprinttag"]["date"])

    def test_full_dates(self):
        for name, source in self.pinned.items():
            with self.subTest(name):
                self.assertRegex(source["date"], FULL_DATE)
                self.assertRegex(source["commit"], r"^[0-9a-f]{40}$")


if __name__ == "__main__":
    unittest.main()
