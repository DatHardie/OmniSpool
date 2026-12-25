"""The tests before a release, with simulated tags: tst_release.py omnispool-cli fake_reader tst_hardware."""
import contextlib
import http.server
import io
import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import release_round  # noqa: E402
import release_tests  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
CLI, FAKE, APP_TEST = sys.argv[1:4]
FW = json.loads((ROOT / "firmware" / "images" / "OmniSpool-rp2040.json").read_text(encoding="utf-8"))["fw"]
# Write commands that fail: each step, the password in sector 0 only (81), the clone, the passwords of the ICODE SLIX2
FAILURES = (("ntag213", 1), ("ntag213", 3), ("ntag213", 5), ("ntag213", 14), ("classic", 4), ("classic", 81), ("classic", 120),
            ("slix2", 20), ("slix2", 60), ("slix2", 67), ("slix2", 73), ("slix2", 75), ("slix2", 112))
UIDS = {"ntag213": "04A1B2C3D4E5F6", "ntag215": "04A1B2C3D4E5F6", "classic": "3A1C6DAE", "slix2": "E0040108662F6FBC"}


class Rounds(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.dir = Path(tmp.name)
        self.cli = release_round.Cli(CLI, self.dir)
        self.said = []
        release_round.Round.pause = 0

    def reader(self, kind, fail_at=0, failures=1, fw=FW):
        fake = subprocess.Popen([FAKE, kind, str(fw), str(fail_at), str(failures)], stdout=subprocess.PIPE, text=True)
        self.fake = fake
        self.addCleanup(fake.stdout.close)
        self.addCleanup(fake.wait)
        self.addCleanup(fake.kill)
        self.tcp = int(fake.stdout.readline())
        return f"wifi:127.0.0.1:{self.tcp}"

    def state(self):
        with socket.create_connection(("127.0.0.1", self.tcp), 10) as s, s.makefile("rw", encoding="utf-8") as f:
            f.readline()  # ready
            f.write('{"cmd":"fakestate"}\n')
            f.flush()
            return json.loads(f.readline())

    def round(self, kind, uid=None, **more):
        port = self.reader(kind, **more)
        index = json.loads((ROOT / "data" / "bambu_dumps" / "index.json").read_text(encoding="utf-8"))
        dumps = index["materials"]["PLA"]
        several = next(uids for uids in dumps.values() if len(uids) >= 2)
        return release_round.Round(self.cli, port, uid or UIDS[kind], several, self.said.append)

    def all_of(self, kind, parts):
        r = self.round(kind)
        self.assertEqual(r.look(), parts)
        self.assertEqual(self.state()["writes"], 0)
        self.assertTrue(r.run(parts, self.dir, endurance=2), self.said)
        self.assertEqual(r.passed, [*parts, "endurance (2 times each)"])
        # Every format twice, in any order
        order = next(line for line in self.said if line.startswith("  order: ")).split()[1:]
        self.assertEqual(sorted(order), sorted(parts * 2))
        # As announced; the endurance part: a write and a reset each, block 0 back after clones
        self.assertEqual(r.written, sum(release_round.WRITES[p] for p in parts) + 4 * len(parts) + ("bambu" in parts))
        self.assertEqual(r.empty()["tag"]["uid"], UIDS[kind])
        self.assertTrue(self.state()["open"])

    def test_ntag213(self):
        self.all_of("ntag213", ["openspool", "tigertag"])

    def test_ntag215(self):
        self.all_of("ntag215", ["openspool", "tigertag"])

    def test_classic(self):
        self.all_of("classic", ["openspool", "bambu"])

    # A reader without raw frames
    def test_no_magic_search(self):
        r = self.round("unprobed", uid=UIDS["classic"])
        self.assertEqual(r.look(), ["openspool"])
        self.assertIn("bambu (this reader does not look for magic tags)", r.left)

    def test_slix2(self):
        self.all_of("slix2", ["openprinttag"])

    def test_app(self):
        """The app's window writes and reads: a changed text shows here, not only with a real tag."""
        sketch = (ROOT / "firmware" / "OmniSpool" / "OmniSpool.ino").read_text(encoding="utf-8")
        fw = int(re.search(r"FW_VERSION = (\d+)", sketch)[1])
        for kind, test in (("ntag213", "appWriteProtectReadUnprotect"), ("ntag215", "appWriteProtectReadUnprotect"),
                           ("classic", "appMfcWriteProtectRead")):
            with self.subTest(kind):
                env = dict(os.environ, OMNISPOOL_TEST_PORT=self.reader(kind, fw=fw), OMNISPOOL_TEST_UID=UIDS[kind],
                           OMNISPOOL_NO_KEYCHAIN="1", LC_ALL="C")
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
        """A write fails somewhere: reported, no data and no password left."""
        for kind, at in FAILURES:
            with self.subTest(kind, at=at):
                self.said.clear()
                # The command line tries NFC-V blocks again
                r = self.round(kind, fail_at=at, failures=4 if kind == "slix2" else 1)
                self.assertFalse(r.run(r.look(), self.dir), self.said)
                self.assertTrue(any("FAILED" in line for line in self.said))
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


class Program(unittest.TestCase):
    def run_main(self, *args):
        with tempfile.TemporaryDirectory() as folder:
            run = subprocess.run([sys.executable, ROOT / "tests" / "release_tests.py", "--output", Path(folder) / "out", *args],
                                 capture_output=True, text=True, encoding="utf-8", input="")
        return run.returncode, run.stdout + run.stderr

    def test_wrong_calls(self):
        for args in (["--reader", "/dev/ttyUSB0"], ["--reader", "=04A1B2C3D4E5F6"], ["--reader", "x=04A1"],
                     ["--reader", "x=04A1B2C3D4E5XX"], ["--endurance", "0"], ["--endurance", "-3"], ["--endurance", "x"],
                     ["--skip", "readers"], ["--endurance", "5"], ["--settings"], ["--flash"],
                     ["--reader", "x=04A1B2C3D4E5F6"]):  # the last one: no terminal, no --yes
            with self.subTest(args):
                self.assertEqual(self.run_main(*args)[0], 2)

    def test_foreign_folder(self):
        with tempfile.TemporaryDirectory() as folder:
            file = Path(folder) / "mine.txt"
            file.write_text("x")
            self.assertEqual(self.run_main("--output", folder)[0], 2)
            self.assertTrue(file.exists())

    def test_not_run_is_told(self):
        code, text = self.run_main("--build", Path(CLI).parent, "--skip", "tests", "--skip", "firmware")
        self.assertEqual(code, 0, text)
        for part in ("tests", "firmware", "readers", "settings", "endurance", "Spoolman", "keychain"):
            self.assertRegex(text, rf"(?m)^not run  {part}")

    def test_spoolman_with_data(self):
        server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), Server)
        self.addCleanup(server.server_close)
        self.addCleanup(server.shutdown)
        threading.Thread(target=server.serve_forever, daemon=True).start()
        with contextlib.redirect_stdout(io.StringIO()):
            release_tests.spoolman(None, f"http://127.0.0.1:{server.server_port}", None)
        self.assertEqual(release_tests.results[-1][1], "FAILED")
        self.assertIn("has data", release_tests.results[-1][2])
        self.assertEqual(Server.changes, 0)


if __name__ == "__main__":
    unittest.main(argv=sys.argv[:1] + sys.argv[4:])
