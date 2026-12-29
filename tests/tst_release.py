"""The tests before a release, with simulated tags: tst_release.py omnispool-cli fake_reader tst_hardware."""
import argparse
import contextlib
import hashlib
import http.server
import io
import json
import os
import re
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from unittest import mock

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import release_round  # noqa: E402
import release_tests  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
CLI, FAKE, APP_TEST = sys.argv[1:4]
FW = json.loads((ROOT / "firmware" / "images" / "OmniSpool-rp2040.json").read_text(encoding="utf-8"))["fw"]
# tst_hardware wants the version of the sketch
SKETCH_FW = int(re.search(r"FW_VERSION = (\d+)",
                          (ROOT / "firmware" / "OmniSpool" / "OmniSpool.ino").read_text(encoding="utf-8"))[1])
PROTECT = "overwrite, set a password"
# Tag, step, command, number, what is done anyway
# NFC-V: 21 block, B404 password, B604 protection
FAILURES = (("ntag213", "write", "ntagwrite", 1, ""),
            ("ntag213", PROTECT, "ntagwrite", 1, ""),
            ("ntag213", PROTECT, "ntagwrite", 1, "half"),
            ("ntag213", PROTECT, "ntagprotect", 1, ""),
            ("ntag213", PROTECT, "ntagprotect", 1, "all"),
            ("ntag213", "unprotect", "ntagunprotect", 1, ""),
            ("classic", "write", "mfcwrite", 4, ""),
            ("classic", PROTECT, "mfcwrite", 3, "half"),
            ("classic", PROTECT, "mfcwrite", 13, "all"),  # the directory, written last
            ("classic", "unprotect", "mfcwrite", 16, ""),  # the password in sector 0 only
            ("classic", "clone", "mfcwrite", 1, "all"),  # the UID is changed
            ("classic", "clone", "mfcwrite", 7, ""),
            ("obeying", "clone", "mfcwrite", 1, "all"),
            ("obeying", "clone", "mfcwrite", 7, ""),
            ("obeying", "clone after the reset", "mfcwrite", 1, "all"),
            ("obeying", "clone after the reset", "mfcwrite", 7, ""),
            ("slix2", "set up and write", "21", 10, ""),
            ("slix2", "set up and write", "21", 10, "all"),
            ("slix2", "set a password", "21", 1, ""),
            ("slix2", "set a password", "B40401", 1, ""),
            ("slix2", "set a password", "B40402", 1, ""),
            ("slix2", "set a password", "B604", 1, ""),
            ("slix2", "set a password", "B604", 1, "all"),
            ("slix2", "set a password", "B40404", 1, ""),
            ("slix2", "change, keep the password", "21", 1, ""),
            ("slix2", "unprotect", "B604", 1, ""),
            ("slix2", "unprotect", "B40402", 1, ""))
# Only a warning there: the next check fails
NOTICED = {("set a password", "B40404"): "all passwords are set"}
# UIDs of made-up dumps, the last one unusable
DUMPS = ("0A0B0C0D", "1A2B3C4D")
WRONG_ACCESS = "2A3B4C5D"
UIDS = {"ntag213": "04A1B2C3D4E5F6", "ntag215": "04A1B2C3D4E5F6", "classic": "3A1C6DAE", "obeying": "3A1C6DAE",
        "slix2": "E0040108662F6FBC"}


def made_dump(uid, access="878787", data=b""):
    """Block 0, then data; without keys, they follow from the UID."""
    number = bytes.fromhex(uid)
    check = bytes([number[0] ^ number[1] ^ number[2] ^ number[3]])
    blocks = (number + check + bytes.fromhex("080400") + bytes(8) + data).ljust(48 * 16, b"\0")
    trailer = bytes(6) + bytes.fromhex(access) + b"\x69" + bytes(6)
    return b"".join(blocks[at:at + 48] + trailer for at in range(0, len(blocks), 48))


def made_files():
    """A few files of each project."""
    product = {"id": 7, "name": "Red", "series": "PETG", "sku": "K", "measure": "1 kg", "RFID_Data": {
        "id_type": 142, "id_material": 200, "id_aspect1": 104, "id_aspect2": None, "data1": 56, "data2": 230, "data3": 250,
        "data4": 50, "data5": 6, "data6": 70, "data7": 90, "color_r": 1, "color_g": 2, "color_b": 3, "color_a": 255}}
    tiger = {"id_brand": [{"id": 1, "name": release_round.TIGERTAG["brand"], "type_ids": [142]}],
             "id_material": [{"id": number, "label": name, "material_type": name, "product_type_id": 142, "recommended": {}}
                             for number, name in ((100, "PLA"), (200, "PETG"))],
             "id_aspect": [{"id": 104, "label": "Basic", "color_count": 1}],
             "brands/index": {"brands": [{"id_brand": 1, "entries": 1, "bytes": 1, "file": "id_one.json", "sha256": "a" * 64}]},
             "brands/id_one": [product]}
    dumps = {f"PLA/PLA Basic/Black/{uid}": made_dump(uid) for uid in DUMPS}
    dumps["PLA/PLA Basic/Red/" + WRONG_ACCESS] = made_dump(WRONG_ACCESS, access="000000")
    dumps["PLA/PLA Matte/Black/" + DUMPS[0]] = made_dump(DUMPS[0], data=b"twice")
    return {"openspool": {"filaments/one.json": b'{"manufacturer": "One", "filaments": []}'},
            "openprinttag": {"data/brands/one.yaml": b"slug: one\nname: One\n"},
            "tigertag": {f"database/{name}.json": json.dumps(rows).encode() for name, rows in tiger.items()},
            "bambu": {f"{folder}/x-dump.bin": dump for folder, dump in dumps.items()}}


def write_database(folder, kind, commit, files):
    """As the program stores them (OscOriginals.h), without the Git ids."""
    data, places, tables, uids = b"OSFILES1" + bytes(24), b"", b"", []
    paths = sorted(files, key=lambda path: path.split("/"))
    folders = sorted({path.rpartition("/")[0] for path in paths}, key=lambda path: path.split("/"))
    for place in folders:
        table, count = b"", 0
        for path in paths:
            if path.rpartition("/")[0] != place:
                continue
            name = path.rpartition("/")[2].encode()
            table += struct.pack("<II20x", len(data), len(files[path]))
            if kind == "bambu":
                uid = int.from_bytes(files[path][:4])
                uids.append((uid, len(data)))
                table += struct.pack("<I", uid)
            table += bytes([len(name)]) + name
            data += files[path]
            count += 1
        places += struct.pack("<II20xH", len(table), count, len(place)) + place.encode()
        tables += table
    index = release_tests.INDEX_HEAD.pack(b"OSINDEX1", data[8:24], b"2026-01-02T03:04:05Z", bytes.fromhex(commit), 1, len(data),
                                          len(folders), len(places), len(files), len(tables), len(uids)) + places + tables
    index += b"".join(struct.pack("<II", *entry) for entry in sorted(uids))
    folder.mkdir(parents=True, exist_ok=True)
    (folder / f"{kind}.data").write_bytes(data)
    (folder / f"{kind}.index").write_bytes(index + hashlib.sha1(index).digest())


def setUpModule():
    """A build of its own: this CLI, the shipped firmware, a few files as databases."""
    global BUILD
    tmp = tempfile.TemporaryDirectory()
    unittest.addModuleCleanup(tmp.cleanup)
    BUILD = Path(tmp.name)
    for file in (Path(CLI), *Path(CLI).parent.glob("*.dll")):
        shutil.copy(file, BUILD)
    shutil.copytree(ROOT / "firmware" / "images", BUILD / "firmware")
    sources = json.loads((ROOT / "data" / "sources.json").read_text(encoding="utf-8"))
    for kind, files in made_files().items():
        write_database(BUILD / "data" / "originals", kind, sources[release_tests.DATABASES[kind]]["commit"], files)


class Rounds(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)
        self.cli = release_tests.own_cli(BUILD, self.dir)
        self.said = []
        release_round.Round.pause = 0

    def reader(self, kind, fw=FW):
        fake = subprocess.Popen([FAKE, kind, str(fw)], stdout=subprocess.PIPE, text=True)
        self.fake = fake
        self.addCleanup(fake.stdout.close)
        self.addCleanup(fake.wait)
        self.addCleanup(fake.kill)
        self.tcp = int(fake.stdout.readline())
        return f"wifi:127.0.0.1:{self.tcp}"

    def ask(self, **command):
        with socket.create_connection(("127.0.0.1", self.tcp), 10) as s, s.makefile("rw", encoding="utf-8") as f:
            f.readline()  # ready
            f.write(json.dumps(command) + "\n")
            f.flush()
            return json.loads(f.readline())

    def state(self):
        return self.ask(cmd="fakestate")

    def fail_in(self, r, step, **fault):
        """Writes fail only within the first step of this name."""
        run, steps = r.ok, [step]

        def ok(name, *args, **more):
            if name not in steps:
                return run(name, *args, **more)
            steps.clear()
            self.ask(cmd="fakefail", **fault)
            try:
                return run(name, *args, **more)
            finally:
                self.ask(cmd="fakefail")

        r.ok = ok

    def round(self, kind, uid=None, **more):
        port = self.reader(kind, **more)
        return release_round.Round(self.cli, port, uid or UIDS[kind], DUMPS, self.said.append)

    def all_of(self, kind, parts):
        r = self.round(kind)
        self.assertEqual(r.look(), parts)
        self.assertEqual(self.state()["writes"], 0)
        self.assertTrue(r.run(parts, self.dir, endurance=2), self.said)
        self.assertEqual(r.passed, [*parts, "endurance (2 times each)"])
        # Every format twice, in any order
        order = next(line for line in self.said if line.startswith("  order: ")).split()[1:]
        self.assertEqual(sorted(order), sorted(parts * 2))
        # As announced
        self.assertEqual(r.written, release_round.writes(parts, 2)[kind == "obeying"])
        self.assertEqual(r.empty()["tag"]["uid"], UIDS[kind])
        self.assertTrue(self.state()["open"])

    def test_ntag213(self):
        self.all_of("ntag213", ["openspool", "tigertag"])

    def test_ntag215(self):
        self.all_of("ntag215", ["openspool", "tigertag"])

    def test_classic(self):
        self.all_of("classic", ["openspool", "bambu"])
        self.assertIn("  AMS check: writable", self.said)
        self.assertIn("  ok  clone over a clone", self.said)

    # Block 0 of a clone needs a reset
    def test_classic_obeying(self):
        self.all_of("obeying", ["openspool", "bambu"])
        self.assertIn("  AMS check: safe", self.said)
        self.assertIn("  ok  clone over a clone", self.said)
        self.assertIn("  ok  clone after the reset", self.said)

    def test_writes(self):
        for parts, endurance, count in ((["openspool"], 0, (7,)), (["openspool", "tigertag"], 3, (24,)),
                                        (["openspool", "bambu"], 0, (11, 12)), (["openspool", "bambu", "app"], 2, (27, 28)),
                                        (["protocol"], 0, (0,))):
            with self.subTest(parts, endurance=endurance):
                self.assertEqual(release_round.writes(parts, endurance), count)

    # A reader without raw frames
    def test_no_magic_search(self):
        r = self.round("unprobed", uid=UIDS["classic"])
        self.assertEqual(r.look(), ["openspool"])
        self.assertIn("bambu (this reader does not look for magic tags)", r.left)

    def test_slix2(self):
        self.all_of("slix2", ["openprinttag"])

    def test_app(self):
        """The app's window writes and reads: a changed text shows here, not only with a real tag."""
        for kind, test in (("ntag213", "appWriteProtectReadUnprotect"), ("ntag215", "appWriteProtectReadUnprotect"),
                           ("classic", "appMfcWriteProtectRead")):
            with self.subTest(kind):
                env = dict(self.cli.env, OMNISPOOL_TEST_PORT=self.reader(kind, fw=SKETCH_FW), OMNISPOOL_TEST_UID=UIDS[kind])
                run = subprocess.run([APP_TEST, test], capture_output=True, text=True, encoding="utf-8", errors="replace",
                                     env=env, timeout=300)
                self.assertEqual(run.returncode, 0, run.stdout + run.stderr)
                self.assertRegex(run.stdout, rf"PASS +: TestHardware::{test}\(\)")
                self.assertTrue(self.state()["open"])

    def test_wrong_tag(self):
        for kind in ("ntag213", "classic", "slix2"):
            with self.subTest(kind), self.assertRaisesRegex(release_round.Failed, "tag analyse"):
                self.round(kind, uid=release_round.NOBODY).look()
            self.assertEqual(self.state()["writes"], 0)

    def test_tag_with_data(self):
        r = self.round("ntag213")
        r.open_spool_write("PLA", name="write")
        before = self.state()["writes"]
        with self.assertRaisesRegex(release_round.Failed, "holds openspool"):
            r.look()
        self.assertEqual(self.state()["writes"], before)

    def test_other_firmware(self):
        for fw in (FW - 1, FW + 1):
            with self.subTest(fw), self.assertRaisesRegex(release_round.Failed, "shipped firmware"):
                self.round("ntag213", fw=fw).look()

    def test_failure_cleans_up(self):
        """A write fails in the step named: reported, no data and no password left."""
        for kind, step, on, at, done in FAILURES:
            with self.subTest(kind, step=step, on=on, at=at, done=done):
                self.said.clear()
                r = self.round(kind)
                self.fail_in(r, step, on=on, at=at, done=done)
                self.assertFalse(r.run(r.look(), self.dir), self.said)
                failed = f"  FAILED  {NOTICED.get((step, on), step)}: "
                self.assertTrue(any(line.startswith(failed) for line in self.said), self.said)
                self.assertFalse(any("NOT CLEAN" in line for line in self.said), self.said)
                self.assertIn("FAILED: ", r.summary())
                self.assertEqual(r.empty()["tag"]["uid"], UIDS[kind])
                self.assertTrue(self.state()["open"])

    def test_password_of_the_app_test(self):
        r = self.round("ntag213")
        parts = r.look()
        r.ok("write", "openspool", "write", "--type", "PLA", "--brand", "X", "--color-hex", "112233", "--min-temp", 200,
             "--max-temp", 220, "--protect", "password", "--password-stdin", stdin=release_round.PASSWORDS[1])
        self.assertFalse(self.state()["open"])
        self.assertFalse(r.run(parts, self.dir), self.said)  # its first write needs the password
        self.assertTrue(self.state()["open"])
        self.assertEqual(r.empty()["content"], "empty")

    def test_tag_gone(self):
        """Lifted for good: told what is needed by hand."""
        r = self.round("classic")
        r.look()
        self.fake.kill()
        self.fake.wait()
        self.assertFalse(r.run(["openspool"], self.dir))
        text = "\n".join(self.said)
        self.assertIn("NOT CLEAN: the tag is not on the reader", text)
        for password in release_round.PASSWORDS:
            self.assertIn(password.strip(), text)

    def test_app_part(self):
        """app() starts tst_hardware, judges it and empties the tag."""
        real = subprocess.run
        for kind, family, test in (("ntag213", "ntag", "appWriteProtectReadUnprotect"),
                                   ("classic", "classic", "appMfcWriteProtectRead")):
            def run(command, **more):
                # The simulated reader passes only this function
                return real([APP_TEST, test] if command[0] == "ctest" else command, **more)

            with self.subTest(kind), mock.patch.object(subprocess, "run", run):
                r = self.round(kind, fw=SKETCH_FW)
                r.family, r.build, r.app_log = family, self.dir, self.dir / "app.txt"
                r.app()
                self.assertIn(f"TestHardware::{test}()", r.app_log.read_text(encoding="utf-8"))
                self.assertEqual(r.empty()["content"], "empty")
                self.assertTrue(self.state()["open"])

    def test_protocol_part(self):
        passed = "1: PASS   : TestHardware::firmwareIso15693()\n"
        skipped = "1: SKIP   : TestHardware::firmwareReaderSetting() No RC522 over SPI\n"
        totals = "1: Totals: 9 passed, 0 failed, 1 skipped\n"
        for code, text, good in ((0, passed + skipped + totals, True), (8, passed + totals, False), (0, passed, False),
                                 (0, totals, False), (8, "", False)):
            r = release_round.Round(self.cli, "x", UIDS["slix2"], [], self.said.append)
            r.build, r.app_log, r.settings = self.dir, self.dir / "app.txt", True
            answer = subprocess.CompletedProcess([], code, text, "")
            with self.subTest(text, code=code), mock.patch.object(subprocess, "run", return_value=answer) as run:
                if good:
                    r.protocol()
                    self.assertEqual(r.left, ["settings (only with an RC522 over SPI)"])
                else:
                    self.assertRaises(release_round.Failed, r.protocol)
                env = run.call_args.kwargs["env"]
                self.assertEqual([env[f"OMNISPOOL_TEST_{name}"] for name in ("PORT", "UID", "SETTINGS")],
                                 ["x", UIDS["slix2"], "1"])

    def test_program(self):
        """release_tests.py itself: the tag named, and another one."""
        for kind, uid, state, code, text, told, written in (
                ("ntag213", UIDS["ntag213"], "ok", 0, "openspool, tigertag; not run: app (needs a serial port)", "12", 12),
                ("classic", UIDS["classic"], "ok", 0, "openspool, bambu; not run: app", "11 or 12", 11),
                ("obeying", UIDS["obeying"], "ok", 0, "openspool, bambu; not run: app", "11 or 12", 12),
                ("ntag213", release_round.NOBODY, "FAILED", 1, "nothing written. tag analyse: ", None, 0)):
            with self.subTest(kind, state=state):
                port = self.reader(kind)
                got, said = run_main("--build", BUILD, "--skip", "tests", "--skip", "firmware", "--yes",
                                     "--reader", f"{port}={uid}")
                self.assertEqual(got, code, said)
                self.assertRegex(said, rf"(?m)^{state} +{re.escape(port)} with {uid}: .*{re.escape(text)}")
                if told:
                    self.assertIn(f"This writes the tag about {told} times", said)
                    self.assertIn(f"  written {written} times", said)
                self.assertEqual(self.state()["writes"] > 0, state == "ok")
                self.assertTrue(self.state()["open"])

    def only_good_dumps(self, dumps):
        """Only those the program accepts are used."""
        bad = [uid for uid, dump in dumps.items() if not release_tests.can_be_cloned(dump)]
        port = self.reader("classic")
        for uid in bad[:3]:
            answer = self.cli("--port", port, "bambu", "clone", "--dump", uid, "--confirm", "magic-cuid")[1]
            self.assertIn("invalid access bits", answer["message"])
        self.assertEqual(self.state()["writes"], 0)
        with mock.patch.object(release_tests, "Round", side_effect=StopIteration) as made, \
                self.assertRaises(StopIteration), contextlib.redirect_stdout(io.StringIO()):
            release_tests.readers(argparse.Namespace(reader=[("x", "y")]), self.cli, self.dir, self.dir, dumps)
        self.assertEqual(set(made.call_args.args[3]), set(dumps) - set(bad))
        return bad

    def test_dumps(self):
        self.assertFalse(release_tests.can_be_cloned(bytes(1024)))
        dumps = release_tests.read_database(BUILD / "data" / "originals", "bambu")[1]
        self.assertEqual(dumps, {uid: made_dump(uid) for uid in DUMPS} | {WRONG_ACCESS: made_dump(WRONG_ACCESS, access="000000")})
        self.assertEqual(self.only_good_dumps(dumps), [WRONG_ACCESS])

    def test_databases_of_the_build(self):
        """The real dumps and products, if this build has loaded them."""
        folder = Path(CLI).parent / "data" / "originals"
        if not (folder / "sources.json").exists():
            self.skipTest("the build has not loaded the databases")
        self.cli.env["OMNISPOOL_SHIPPED_ORIGINALS_DIR"] = str(folder)
        dumps = release_tests.read_database(folder, "bambu")[1]
        self.assertGreater(len(dumps), 9000)
        good = sorted(set(dumps) - set(self.only_good_dumps(dumps)))
        for kind, part in (("classic", "bambu"), ("ntag213", "tigertag")):
            with self.subTest(part):
                r = self.round(kind)
                r.dumps = good[:2]
                self.assertIn(part, r.look())
                self.assertTrue(r.run([part], self.dir), self.said)

    def test_spoolman(self):
        tag = (self.reader("classic"), UIDS["classic"])
        for version, reader, text in (("0.27.1", tag, "version 0.27.1"), ("0.27.1", None, "version 0.27.1"),
                                      ("0.26.0", None, "version 0.26.0, too old for tags: refused")):
            with self.subTest(version, reader=reader):
                url, server = serve(self, EmptyServer)
                server.version, server.made, server.count = version, {}, 0
                with contextlib.redirect_stdout(io.StringIO()):
                    release_tests.spoolman(self.cli, url, reader)
                self.assertEqual(release_tests.results[-1], (f"Spoolman {url}", "ok", text))
                self.assertEqual((server.count, server.made), (4, {}))  # made and removed again

    def test_own_settings(self):
        file = self.dir / "OmniSpool" / "OmniSpool.ini"
        file.parent.mkdir()
        file.write_text("[spoolman]\nurl=http://127.0.0.1:9\n")
        self.assertEqual(self.cli("spoolman", "check", "--user", "")[1]["code"], "network")

    def test_never_permanent(self):
        for step in release_round.PERMANENT:
            with self.assertRaises(ValueError):
                self.cli("openspool", "write", "--confirm", step)


class Server(http.server.BaseHTTPRequestHandler):
    """Spoolman with one spool of somebody."""
    changes = 0

    def do_GET(self):
        body = b'[{"id": 1}]' if "spool" in self.path else b"[]"
        self.send_response(200)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_POST(self):
        type(self).changes += 1
        self.send_error(500)

    do_PATCH = do_DELETE = do_POST

    def log_message(self, *args):
        pass


class EmptyServer(Server):
    """Spoolman without data that keeps what is made; the tags lie at the spools."""

    def answer(self, code, body=None):
        text = b"" if code == 204 else json.dumps(body).encode()
        self.send_response(code)
        self.send_header("Content-Length", str(len(text)))
        self.end_headers()
        self.wfile.write(text)

    def path_of(self):
        kind, *rest = self.path.partition("?")[0].removeprefix("/api/v1/").split("/")
        return kind, int(rest[0]) if rest else 0, rest[1:]

    def do_GET(self):
        kind = self.path_of()[0]
        if kind == "info":
            return self.answer(200, {"version": self.server.version})
        return self.answer(200, [row for (made, _), row in self.server.made.items() if made == kind])

    def do_POST(self):
        body = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        made = self.server.made
        kind, number, rest = self.path_of()
        if not rest:
            self.server.count += 1
            row = dict(body, id=self.server.count, tags=[])
            if kind == "spool":
                row["filament"] = made["filament", body["filament_id"]]
            made[kind, row["id"]] = row
            return self.answer(200, row)
        if (kind, number) not in made:
            return self.answer(404, {"message": "No such spool"})
        for (_, holder), row in made.items():
            if body["uid"] in [tag["uid"] for tag in row["tags"]]:
                return self.answer(409, {"message": "Linked", "spool_id": holder})
        made[kind, number]["tags"].append({"uid": body["uid"]})
        return self.answer(201, made[kind, number])

    def do_DELETE(self):
        kind, number, rest = self.path_of()
        row = self.server.made.get((kind, number))
        if row is None or (rest and {"uid": rest[1]} not in row["tags"]):
            return self.answer(404, {"message": "Not there"})
        if rest:
            row["tags"].remove({"uid": rest[1]})
        else:
            del self.server.made[kind, number]
        return self.answer(204)


def serve(test, handler):
    server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), handler)
    test.addCleanup(server.server_close)
    test.addCleanup(server.shutdown)
    threading.Thread(target=server.serve_forever, daemon=True).start()
    return f"http://127.0.0.1:{server.server_port}", server


def run_main(*args):
    with tempfile.TemporaryDirectory() as folder:
        run = subprocess.run([sys.executable, ROOT / "tests" / "release_tests.py", "--output", Path(folder) / "out", *args],
                             capture_output=True, text=True, encoding="utf-8", input="")
    return run.returncode, run.stdout + run.stderr


class Program(unittest.TestCase):
    def test_wrong_calls(self):
        for args in (["--reader", "/dev/ttyUSB0"], ["--reader", "=04A1B2C3D4E5F6"], ["--reader", "x=04A1"],
                     ["--reader", "x=04A1B2C3D4E5XX"], ["--endurance", "0"], ["--endurance", "-3"], ["--endurance", "x"],
                     ["--skip", "readers"], ["--endurance", "5"], ["--settings"], ["--flash"],
                     ["--reader", "x=04A1B2C3D4E5F6"]):  # the last one: no terminal, no --yes
            with self.subTest(args):
                self.assertEqual(run_main(*args)[0], 2)

    def test_foreign_folder(self):
        with tempfile.TemporaryDirectory() as folder:
            file = Path(folder) / "mine.txt"
            file.write_text("x")
            self.assertEqual(run_main("--output", folder)[0], 2)
            self.assertTrue(file.exists())

    def test_not_run_is_told(self):
        code, text = run_main("--build", BUILD, "--skip", "tests", "--skip", "firmware")
        self.assertEqual(code, 0, text)
        self.assertRegex(text, r"(?m)^ok       databases$")
        for part in ("tests", "firmware", "images", "readers", "settings", "endurance", "Spoolman", "keychain"):
            self.assertRegex(text, rf"(?m)^not run  {part}")

    def test_databases(self):
        """Not what data/sources.json names: failed, and no reader is touched."""
        def check(change):
            with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()):
                there = Path(folder) / "data" / "originals"
                shutil.copytree(BUILD / "data" / "originals", there)
                change(there)
                dumps = release_tests.databases(Path(folder))
            name, state, text = release_tests.results[-1]
            self.assertEqual((name, dumps is None), ("databases", state == "FAILED"))
            return state, text

        def edit(name, change):
            return lambda there: (there / name).write_bytes(change((there / name).read_bytes()))

        def interrupted(index):
            index = index[:64] + bytes(4) + index[68:-20]
            return index + hashlib.sha1(index).digest()

        damaged = "damaged or not complete"
        self.assertEqual(check(lambda there: None), ("ok", ""))
        for change, text in (
                (shutil.rmtree, "openspool (missing), openprinttag (missing), tigertag (missing), bambu (missing); "),
                (lambda there: (there / "tigertag.data").unlink(), "tigertag (missing); "),
                (lambda there: write_database(there, "bambu", "0" * 40, made_files()["bambu"]), "bambu (another commit); "),
                (edit("openspool.data", lambda data: data[:-1]), f"openspool ({damaged}); "),
                (edit("openspool.data", lambda data: b"OSFILES1" + bytes(15) + b"x" + data[24:]), f"openspool ({damaged}); "),
                (edit("bambu.index", lambda index: index[:-1]), f"bambu ({damaged}); "),
                (edit("bambu.index", lambda index: index[:200] + b"?" + index[201:]), f"bambu ({damaged}); "),
                (edit("bambu.index", lambda index: index[:-20] + bytes(20)), f"bambu ({damaged}); "),
                (edit("tigertag.index", interrupted), f"tigertag ({damaged}); "),
                (edit("openprinttag.index", lambda index: index[:50]), "openprinttag ("),
                (edit("openprinttag.index", lambda index: b""), "openprinttag (")):
            with self.subTest(text):
                state, told = check(change)
                self.assertEqual((state, told[:len(text)]), ("FAILED", text))
        with tempfile.TemporaryDirectory() as folder:
            code, said = run_main("--build", folder, "--skip", "tests", "--skip", "firmware", "--yes",
                                  "--reader", "/dev/none=04A1B2C3D4E5F6")
        self.assertEqual(code, 1, said)
        self.assertRegex(said, r"(?m)^FAILED   databases: openspool \(missing\)")
        self.assertRegex(said, r"(?m)^not run  /dev/none with 04A1B2C3D4E5F6: no databases$")

    def test_images(self):
        def check(change, configured="", system="linux"):
            with tempfile.TemporaryDirectory() as folder, contextlib.redirect_stdout(io.StringIO()):
                shipped, built = Path(folder) / "images", Path(folder) / "ship"
                for place, end in ((shipped, "\n"), (built, "\r\n")):
                    place.mkdir()
                    for board, suffix in (("avr", "hex"), ("rp2040", "uf2")):
                        (place / f"OmniSpool-{board}.{suffix}").write_bytes(b"\x00\x01" + board.encode())
                        (place / f"OmniSpool-{board}.json").write_bytes(f'{{"mcu":"{board}","fw":7}}{end}'.encode())
                (built / "OmniSpool-ra4m1.bin").write_bytes(b"x")  # has no shipped image
                change(shipped, built)
                release_tests.images(shipped, built, configured, system)
            return release_tests.results[-1]

        def lack(folder, board):
            for path in folder.glob(f"OmniSpool-{board}.*"):
                path.unlink()

        self.assertEqual(check(lambda shipped, built: None), ("images", "ok", "2 boards"))
        self.assertEqual(check(lambda shipped, built: (built / "OmniSpool-avr.hex").write_bytes(b"\x00\x02avr")),
                         ("images", "FAILED", "not from these sources: OmniSpool-avr.hex"))
        self.assertEqual(check(lambda shipped, built: (shipped / "OmniSpool-rp2040.json").write_bytes(b'{"mcu":"rp2040","fw":6}')),
                         ("images", "FAILED", "not from these sources: OmniSpool-rp2040.json"))
        self.assertEqual(check(lambda shipped, built: (built / "OmniSpool-rp2040.uf2").unlink()),
                         ("images", "FAILED", "not from these sources: OmniSpool-rp2040.uf2"))
        self.assertEqual(check(lambda shipped, built: lack(built, "avr")),
                         ("images", "not run", "not built here: OmniSpool-avr"))
        self.assertEqual(check(lambda shipped, built: (lack(shipped, "avr"), lack(shipped, "rp2040"))),
                         ("images", "not run", "none shipped"))
        warning = ("CMake Warning at cmake/firmware.cmake:177 (message):\n  OmniSpool: core esp32:esp32 is 4.0.1, "
                   "firmware/images was built with\n  4.0.0: after update_firmware_images adapt THIRD_PARTY_NOTICES.md\n")
        self.assertEqual(check(lambda shipped, built: None, warning),
                         ("images", "not run", "core esp32:esp32 is 4.0.1, not 4.0.0"))
        self.assertEqual(check(lambda shipped, built: (built / "OmniSpool-avr.hex").write_bytes(b"\x00\x02avr"), system="win32"),
                         ("images", "not run", "the shipped ones are built on Linux"))

    def test_own_data(self):
        shipped = dict.fromkeys(("OMNISPOOL_FIRMWARE_DIR", "OMNISPOOL_SHIPPED_ORIGINALS_DIR"), "elsewhere")
        own = dict.fromkeys(("OMNISPOOL_ORIGINALS_DIR", "OMNISPOOL_BAMBU_SCANS_DIR", "OMNISPOOL_SETTINGS_DIR"), "elsewhere")
        tools = dict.fromkeys(("OMNISPOOL_ESPTOOL", "OMNISPOOL_AVRDUDE", "OMNISPOOL_DFU_UTIL", "OMNISPOOL_BOSSAC",
                               "OMNISPOOL_UF2_DRIVES", "OMNISPOOL_PROJECTS_URL"), "elsewhere")
        with tempfile.TemporaryDirectory() as scratch, mock.patch.dict(os.environ, shipped | own | tools):
            env = release_tests.own_cli(BUILD, Path(scratch)).env
        self.assertFalse(tools.keys() & env.keys())
        self.assertEqual(env.get("PATH"), os.environ.get("PATH"))
        for name in shipped:
            with self.subTest(name):
                self.assertTrue(Path(env[name]).is_relative_to(BUILD), env[name])
                self.assertTrue(Path(env[name]).exists(), env[name])
        for name in own:
            with self.subTest(name):
                self.assertTrue(Path(env[name]).is_relative_to(scratch), env[name])

    def test_own_environment(self):
        """ctest sees no OmniSpool variable of the shell, only what is asked for."""
        seen = {}

        def step(name, *command, env=None):
            seen[name] = {k: v for k, v in env.items() if k.startswith("OMNISPOOL_") or k == "OTHER"}

        named = dict.fromkeys(("OMNISPOOL_TEST_PORT", "OMNISPOOL_UPDATE_SCREENSHOTS", "OMNISPOOL_ESPTOOL", "OTHER"), "1")
        with mock.patch.dict(os.environ, named), mock.patch.object(release_tests, "step", step):
            release_tests.tests(argparse.Namespace(jobs=1), "build")
            release_tests.keychain("build")
        self.assertEqual(seen, {"tests": {"OTHER": "1"}, "keychain": {"OTHER": "1", "OMNISPOOL_TEST_KEYCHAIN": "1"}})

    def test_spoolman_with_data(self):
        url, _ = serve(self, Server)
        with contextlib.redirect_stdout(io.StringIO()):
            release_tests.spoolman(None, url, None)
        self.assertEqual(release_tests.results[-1][1], "FAILED")
        self.assertIn("has data", release_tests.results[-1][2])
        self.assertEqual(Server.changes, 0)

    def test_errors_become_results(self):
        """No answer, no program, no JSON: the next reader and the summary still come."""
        for error in (subprocess.TimeoutExpired("cli", 1), FileNotFoundError("cli"), ValueError("no JSON")):
            def cli(*args, **more):
                raise error

            with self.subTest(repr(error)), tempfile.TemporaryDirectory() as folder, \
                    contextlib.redirect_stdout(io.StringIO()), \
                    mock.patch.object(release_tests, "OUT", Path(folder), create=True):
                release_tests.results.clear()
                for flash in (True, False):
                    options = argparse.Namespace(reader=[("a", UIDS["classic"]), ("b", UIDS["ntag213"])], flash=flash,
                                                 yes=True, settings=False, endurance=0)
                    self.assertEqual(release_tests.readers(options, cli, Path(folder), Path(folder), {}), [])
                url, server = serve(self, EmptyServer)
                server.version, server.made, server.count = "0.27.1", {}, 0
                release_tests.spoolman(cli, url, None)
                self.assertEqual([state for _, state, _ in release_tests.results], ["FAILED"] * 5)
                self.assertEqual(server.made, {})


if __name__ == "__main__":
    unittest.main(argv=sys.argv[:1] + sys.argv[4:])
