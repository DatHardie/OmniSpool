"""Round with a real reader and tag for release_tests.py, only through omnispool-cli."""
import json
import os
import random
import re
import subprocess
import time

# Known throwaway passwords: stopped rounds never close tags
PASSWORD = "11223344AABB\n"
PASSWORDS = (PASSWORD, "55667788CCDD\n")  # the second one: tst_hardware
WRONG = "99999999AABB\n"
NOBODY = "04AABBCCDDEE80"
OPENSPOOL = {"type": "PLA", "brand": "X", "color_hex": "112233", "min_temp": 200, "max_temp": 220}
OPENPRINTTAG = {"main": {"material_class": "FFF", "material_type": "PLA", "brand_name": "OmniSpool Test",
                         "material_name": "Release test", "primary_color": "#ff0000", "min_print_temperature": 205,
                         "max_print_temperature": 225, "min_bed_temperature": 50, "max_bed_temperature": 60,
                         "nominal_netto_full_weight": 1000, "filament_diameter": 1.75},
                "aux": {"consumed_weight": 120}}
TIGERTAG = {"material": "PETG", "brand": "Prusament", "colors": ["#112233"], "weight": 1000, "min_temp": 230,
            "max_temp": 250}
# Writes per round, told before it starts
WRITES = {"openspool": 7, "bambu": 4, "tigertag": 5, "openprinttag": 8, "app": 7, "protocol": 0}
# The parts that are tag formats
FORMATS = ("openspool", "bambu", "tigertag", "openprinttag")
# Never confirmed here: they change tags for good
PERMANENT = {"lock-permanent", "ntag-cc", "magic-fuid", "magic-ufuid", "tigertag-signed"}


def writes(parts, endurance=0):
    """Writes of a whole round. A Gen 2 tag that keeps to the access bits takes one more, known after the first clone."""
    bambu = "bambu" in parts
    count = sum(WRITES[p] for p in parts) + 2 * endurance * sum(p in FORMATS for p in parts)
    count += bool(bambu and endurance)  # block 0 back
    return (count, count + 1) if bambu else (count,)


class Failed(Exception):
    pass


class Cli:
    """omnispool-cli without keychain, with settings, scans and databases of its own."""

    def __init__(self, program, folder, env=None):
        self.program = str(program)
        self.env = dict(env or os.environ, OMNISPOOL_NO_KEYCHAIN="1", QT_QPA_PLATFORM="offscreen", LC_ALL="C",
                        OMNISPOOL_SETTINGS_DIR=str(folder), OMNISPOOL_BAMBU_SCANS_DIR=str(folder / "scans"),
                        OMNISPOOL_ORIGINALS_DIR=str(folder / "originals"))
        for name in ("OMNISPOOL_TEST_PORT", "OMNISPOOL_TEST_KEYCHAIN"):
            self.env.pop(name, None)

    def __call__(self, *args, stdin="", timeout=300):
        """Exit code and the JSON answer."""
        if PERMANENT & set(args):
            raise ValueError("permanent step in a test round")
        run = subprocess.run([self.program, "--json", *map(str, args)], input=stdin, capture_output=True, text=True,
                             encoding="utf-8", timeout=timeout, env=self.env)
        lines = [line for line in run.stdout.splitlines() if line.startswith("{")]
        return run.returncode, json.loads(lines[-1]) if lines else {"code": "no_output", "message": run.stderr[-300:]}


class Round:
    """All steps for the tag on one reader. Stops at the first failure and cleans up."""
    pause = 5  # s, before looking for the tag again
    failed = None

    def __init__(self, cli, port, uid, dumps, say=print):
        self.cli, self.port, self.uid, self.dumps, self.say = cli, port, uid.upper(), dumps, say
        self.now = self.uid  # a Bambu Lab clone changes it
        self.dump = self.block0 = self.family = None
        self.clones = ()
        self.build = self.app_log = None  # with them also tst_hardware
        self.settings = False
        self.written = 0
        self.passed = []
        self.left = []  # not run, and why
        self.reader = self.tag = ""
        self.magic = []

    # -- calls ----------------------------------------------------------

    def on_reader(self, *args, stdin="", uid=None):
        return self.cli("--port", self.port, *(("--uid", uid or self.now) if uid != "" else ()), *args, stdin=stdin)

    def ok(self, name, *args, stdin="", uid=None, writes=False):
        code, answer = self.on_reader(*args, stdin=stdin, uid=uid)
        self.check(name, code == 0, answer)
        self.written += writes
        self.answer = answer
        return answer["result"]

    def refused(self, name, want, *args, stdin="", uid=None):
        """Any of the codes in want; the tag stays as it is."""
        code, answer = self.on_reader(*args, stdin=stdin, uid=uid)
        self.check(name, code != 0 and answer.get("code") in want, answer)

    def check(self, name, good, seen=""):
        if not good:
            if isinstance(seen, dict):
                seen = {k: seen.get(k) for k in ("code", "message", "result")}
            raise Failed(f"{name}: {str(seen)[:400]}")
        self.say(f"  ok  {name}")

    def analysis(self):
        return self.ok("tag analyse", "tag", "analyse")

    # -- rounds ----------------------------------------------------------

    def open_spool_write(self, kind, *more, name, stdin="", refused=()):
        args = ["openspool", "write", "--type", kind, "--brand", OPENSPOOL["brand"], "--color-hex", OPENSPOOL["color_hex"],
                "--min-temp", OPENSPOOL["min_temp"], "--max-temp", OPENSPOOL["max_temp"], *more]
        if refused:
            return self.refused(name, refused, *args, stdin=stdin)
        return self.ok(name, *args, stdin=stdin, writes=True)

    def open_spool_is(self, kind, protection):
        r = self.ok(f"read back: {kind}, {protection}", "openspool", "read")
        want = dict(OPENSPOOL, type=kind)
        self.check("the values are the same", {k: r["data"].get(k) for k in want} == want, r["data"])
        self.check("the protection is right", r["protection"] == protection, r["protection"])

    def openspool(self):
        write = self.open_spool_write
        given = ("--password-stdin",)
        write("PLA", name="write")
        self.open_spool_is("PLA", "none")
        write("PETG", "--protect", "password", *given, name="overwrite, set a password", stdin=PASSWORD)
        self.open_spool_is("PETG", "password")
        write("PLA", name="write without the password", refused=("password_needed",))
        write("PLA", "--protect", "keep", *given, name="wrong password", stdin=WRONG, refused=("password_needed",))
        write("PLA", "--protect", "none", name="remove it without the password", refused=("password_needed",))
        write("PLA", "--protect", "none", *given, name="remove it unconfirmed", stdin=PASSWORD, refused=("declined",))
        # Only a back door leaves a way: asked
        asks = ("declined",) if {"gen1a", "uscuid", "gen4gtu"} & set(self.magic) else ()
        self.refused("reset a protected tag", ("password_needed", "not_possible", *asks), "tag", "reset")
        self.open_spool_is("PETG", "password")
        write("ABS", "--protect", "keep", *given, name="overwrite, keep the password", stdin=PASSWORD)
        self.open_spool_is("ABS", "password")
        write("PLA", "--protect", "none", *given, "--confirm", "protection-remove", name="overwrite, remove the password",
              stdin=PASSWORD)
        write("PETG", "--protect", "password", *given, name="set it again", stdin=PASSWORD)
        self.ok("unprotect", "openspool", "unprotect", *given, stdin=PASSWORD, writes=True)
        self.refused("unprotect an open tag", ("not_protected",), "openspool", "unprotect", *given, stdin=PASSWORD)
        self.open_spool_is("PETG", "none")
        if self.dumps:
            # Magic tags could be written: asks first
            self.refused("clone onto OpenSpool data", ("refused", "wrong_tag", "declined"), "bambu", "clone", "--dump",
                         self.dumps[0])
        self.open_spool_is("PETG", "none")
        self.reset()

    def bambu(self):
        read = {"cmd": "mfcread", "uid": self.now, "block": 0, "count": 1, "key": "F" * 12}
        self.block0 = self.raw("read block 0", read)["data"]
        dump, other = random.sample(self.dumps, 2)
        self.dump, self.clones = dump, (dump, other)
        self.say(f"  dump {dump}, block 0 was {self.block0}")
        clone = ("bambu", "clone", "--dump", dump)
        self.refused("clone unconfirmed", ("declined",), *clone)
        r = self.ok("clone", *clone, "--confirm", "magic-cuid", writes=True)
        self.now = dump
        self.check("the clone is verified", r["verified"], r)
        self.say(f"  AMS check: {r['ams']}")
        self.check("the AMS check has a result", r["ams"] in ("safe", "writable"), r)
        # Safe: block 0 keeps to the access bits
        obeys = r["ams"] == "safe"
        first = self.ok("read the clone", "bambu", "read", "--no-save")["dump"]
        self.check("it has the UID of the dump", first["uid"] == dump, first["uid"])
        clone = ("bambu", "clone", "--dump", other)
        confirmed = (*clone, "--confirm", "magic-cuid")
        self.refused("clone over a clone unconfirmed", ("refused",) if obeys else ("declined",), *clone)
        if obeys:
            self.refused("clone over a clone", ("refused",), *confirmed)
        self.open_spool_write("PLA", name="OpenSpool over a clone", refused=("refused", "not_possible"))
        again = self.ok("read the clone again", "bambu", "read", "--no-save")["dump"]
        self.check("all 64 blocks are the same", again["blocks"] == first["blocks"] and len(first["blocks"]) == 64)
        if obeys:
            self.reset()
        r = self.ok("clone after the reset" if obeys else "clone over a clone", *confirmed, writes=True)
        self.now = self.dump = other
        self.check("the second clone is verified", r["verified"], r)
        self.reset()
        self.restore_block0()

    def tigertag(self):
        def is_data(want, name):
            r = self.ok(name, "tigertag", "read")
            self.check("the values are the same", r["data"] == want and r["signature"] == "none", r)

        def write(data, name, *more):
            return self.ok(name, "tigertag", "write", "--data", "-", *more, stdin=json.dumps(data), writes=True)["data"]

        product = self.cli("tigertag", "products", "--brand", TIGERTAG["brand"])[1]["result"]["products"][0]
        written = write({"product": product["product"], "remaining": 750}, "write a product")
        self.check("it is the product", written["kind"] == "tigertag+" and written["name"] == product["name"], written)
        is_data(written, "read it")
        written = write(TIGERTAG, "overwrite with own values")
        self.check("they are the values", {k: written[k] for k in TIGERTAG} == TIGERTAG, written)
        is_data(written, "read them")
        self.check("it is the same", write(self.answer, "write the output of read") == written)
        self.open_spool_write("PLA", name="OpenSpool over TigerTag unconfirmed", refused=("declined",))
        self.open_spool_write("PLA", "--confirm", "openspool-overwrite", name="OpenSpool over it")
        self.refused("TigerTag over OpenSpool unconfirmed", ("declined",), "tigertag", "write", "--data", "-",
                     stdin=json.dumps(TIGERTAG))
        self.open_spool_is("PLA", "none")
        self.reset()

    def openprinttag(self):
        given = ("--protect", "password", "--password-stdin")

        def write(name, data, *more, stdin=None, refused=()):
            # stdin holds the password: data from a file
            self.data_file.write_text(json.dumps({"data": data}), encoding="utf-8")
            args = ["openprinttag", "write", "--data", self.data_file, *more]
            if refused:
                return self.refused(name, refused, *args, stdin=stdin or "")
            return self.ok(name, *args, stdin=stdin or "", writes=True)

        def holds(kind, protection):
            r = self.ok(f"read back: {kind}, {protection}", "openprinttag", "read")
            want = dict(OPENPRINTTAG["main"], material_type=kind)
            self.check("the values are the same", {k: r["data"]["main"].get(k) for k in want} == want, r["data"])
            self.check("the protection is right", r["protection"] == protection, r["protection"])

        changed = {"main": {"material_type": "PETG"}}
        write("set up and write", OPENPRINTTAG)
        holds("PLA", "none")
        write("new spool unconfirmed", OPENPRINTTAG, "--clear", refused=("declined",))
        known = write("new spool", OPENPRINTTAG, "--clear", "--confirm", "openprinttag-replace")["warnings"]
        seen = write("set a password", changed, *given, stdin=PASSWORD)["warnings"]
        # Privacy and destroy password: only a warning
        self.check("all passwords are set", seen == known, seen)
        holds("PETG", "password")
        write("write without the password", {"main": {"material_type": "ABS"}}, refused=("password_needed",))
        self.refused("wrong password", ("password_needed",), "openprinttag", "unprotect", "--password-stdin", stdin=WRONG)
        holds("PETG", "password")
        write("change, keep the password", {"main": {"material_type": "ABS"}}, "--protect", "keep", "--password-stdin",
              stdin=PASSWORD)
        holds("ABS", "password")
        self.unprotect_slix2()
        self.refused("unprotect an open tag", ("not_protected",), "openprinttag", "unprotect", "--password-stdin",
                     stdin=PASSWORD)
        holds("ABS", "none")
        self.reset()
        block = ("type5", "write", "--block", "10", "--hex")
        self.refused("write a block unconfirmed", ("declined",), *block, "CAFE0001")
        self.refused("write the counter", ("refused",), "type5", "write", "--block", "79", "--hex", "00000000", "--confirm",
                     "block-write")
        before = self.ok("write a block", *block, "CAFE0001", "--confirm", "block-write", writes=True)["before"]
        r = self.ok("write it back", *block, before, "--confirm", "block-write", writes=True)
        self.check("it held the new bytes", r["before"] == "CAFE0001", r)

    def unprotect_slix2(self):
        r = self.ok("unprotect", "openprinttag", "unprotect", "--password-stdin", stdin=PASSWORD, writes=True)
        # Privacy and destroy password, too
        self.check("all passwords are as delivered", not r["warnings"], r["warnings"])

    def app(self):
        """The app's window at this reader."""
        self.written += WRITES["app"] - 1
        self.hardware_test("appMfcWriteProtectRead" if self.family == "classic" else "appWriteProtectReadUnprotect")
        self.reset()

    def protocol(self):
        """No window for this tag, only the reader protocol."""
        self.hardware_test("firmwareIso15693")

    def hardware_test(self, needed):
        env = dict(self.cli.env, OMNISPOOL_TEST_PORT=self.port, OMNISPOOL_TEST_UID=self.now,
                   OMNISPOOL_TEST_SETTINGS=str(int(self.settings)))
        # ctest knows where it is, stops it itself
        run = subprocess.run(["ctest", "--test-dir", str(self.build), "-R", "^tst_hardware$", "-V", "--timeout", "1200",
                              "--no-tests=error"], capture_output=True, text=True, encoding="utf-8", errors="replace", env=env)
        self.app_log.write_text(run.stdout + run.stderr, encoding="utf-8")

        def lines(what):
            return re.findall(rf"^(?:\d+: )?({what}.*)", run.stdout, re.M)

        totals = lines("Totals: ")
        self.check(f"tst_hardware: {totals[-1] if totals else 'no result'}",
                   run.returncode == 0 and totals and lines(rf"PASS +: TestHardware::{needed}\(\)"),
                   f"{[line[:120] for line in lines('FAIL')]}, see {self.app_log}")
        if self.settings and lines("SKIP +: TestHardware::firmwareReaderSetting"):
            self.left.append("settings (only with an RC522 over SPI)")

    def once(self, kind, color):
        """Writes one format and reads it back. Returns what was wrong, or nothing."""
        if kind == "bambu":
            dump = random.choice(self.dumps)
            self.dump, self.clones = dump, (*self.clones, dump)
            write, read = ("bambu", "clone", "--dump", dump, "--confirm", "magic-cuid"), ("bambu", "read", "--no-save")
            stdin, seen = "", lambda r: r["dump"]["uid"] == dump
        elif kind == "tigertag":
            write, read = ("tigertag", "write", "--data", "-"), ("tigertag", "read")
            stdin = json.dumps(dict(TIGERTAG, colors=["#" + color]))
            seen = lambda r: r["data"]["colors"][0].upper() == "#" + color
        elif kind == "openprinttag":
            main = dict(OPENPRINTTAG["main"], primary_color="#" + color)
            self.data_file.write_text(json.dumps({"data": {"main": main}}), encoding="utf-8")
            write, read, stdin = ("openprinttag", "write", "--data", self.data_file), ("openprinttag", "read"), ""
            seen = lambda r: r["data"]["main"]["primary_color"][1:].upper() == color
        else:
            write = ("openspool", "write", "--type", "PLA", "--brand", "X", "--color-hex", color, "--min-temp", 200,
                     "--max-temp", 220)
            read, stdin, seen = ("openspool", "read"), "", lambda r: r["data"]["color_hex"].upper() == color
        code, answer = self.on_reader(*write, stdin=stdin)
        if code:
            return answer
        self.written += 1
        if kind == "bambu":
            self.now = dump
        code, answer = self.on_reader(*read)
        return None if code == 0 and seen(answer["result"]) else answer

    def endurance(self, count, formats):
        """Every format the tag holds, count times each, in random order: write, read back, reset."""
        order = [kind for kind in formats for _ in range(count)]
        random.shuffle(order)
        self.say(f"  order: {' '.join(order)}")
        times = []
        for i, kind in enumerate(order):
            start = time.monotonic()
            wrong = self.once(kind, f"{random.randrange(1 << 24):06X}")
            if not wrong:
                code, answer = self.on_reader(*self.reset_command())
                self.written += 1
                wrong = answer if code else None
            if wrong:
                raise Failed(f"endurance, {kind}, round {i + 1} of {len(order)}: {str(wrong)[:300]}")
            times.append(time.monotonic() - start)
        times.sort()
        self.check(f"{len(order)} times written, read and reset, {times[0]:.1f} to {times[-1]:.1f} s each", True)
        if self.now != self.uid:
            self.restore_block0()
        else:
            self.empty()

    # -- parts of them ----------------------------------------------------------

    def raw(self, name, command, writes=False):
        code, answer = self.cli("--port", self.port, "reader", "send", "-", "--confirm", "reader-send",
                                stdin=json.dumps(command) + "\n")
        reply = answer.get("result", {}).get("reply", {})
        self.check(name, code == 0 and reply.get("status") == "ok", answer)
        self.written += writes
        return reply

    def reset_command(self):
        # Second question: only for the clone made here
        clone = ("--confirm", "reset-unrecoverable") if self.dump else ()
        return ("tag", "reset", "--confirm", "reset", *clone)

    def reset(self):
        self.refused("reset unconfirmed", ("declined",), "tag", "reset")
        self.ok("reset", *self.reset_command(), writes=True)
        self.empty()

    def empty(self):
        r = self.analysis()
        self.check("the tag is empty", r["content"] == "empty", r["content"])
        return r

    def restore_block0(self):
        self.raw("restore block 0", {"cmd": "mfcwrite", "uid": self.now, "block": 0, "data": self.block0, "key": "F" * 12,
                                     "block0": True}, writes=True)
        self.now = self.uid
        self.empty()
        self.dump = None

    def find_again(self, tries=6):
        """The tag of this round, by its own UID or that of the clone."""
        for i in range(tries):
            found = self.on_reader("tag", "info", uid="")[1].get("result", {}).get("tag", {}).get("uid")
            if found and found in (self.uid, *self.clones):
                self.now = found
                return
            self.say("  Put the tag back on the reader.")
            time.sleep(self.pause)
        raise Failed("the tag is not on the reader")

    def clean_up(self):
        """After a failure: passwords off, data gone, block 0 back."""
        # First, in case it is stopped, too
        self.say(f"  cleaning up; the tests use the passwords {' and '.join(p.strip() for p in PASSWORDS)}")
        if self.dump:
            self.say(f"  the tag {self.uid} becomes a clone of {' or '.join(self.clones)}; its block 0 was {self.block0}")
        try:
            self.find_again()
            for group in ("openspool", "openprinttag"):
                for password in PASSWORDS:
                    self.on_reader(group, "unprotect", "--password-stdin", stdin=password)
            self.on_reader(*self.reset_command())
            self.empty()
            if self.family == "type5":
                # A password may be stored without any protection
                self.data_file.write_text(json.dumps({"data": OPENPRINTTAG}), encoding="utf-8")
                self.ok("set the password", "openprinttag", "write", "--data", self.data_file, "--protect", "password",
                        "--password-stdin", stdin=PASSWORD)
                self.unprotect_slix2()
                self.reset()
            if self.now != self.uid:
                self.restore_block0()
        except (Failed, KeyError, TypeError, OSError, subprocess.TimeoutExpired) as error:
            self.say(f"  NOT CLEAN: {error if isinstance(error, Failed) else repr(error)}")

    # -- the whole thing ----------------------------------------------------------

    def look(self):
        """Reads only. Returns the parts this tag allows, or raises."""
        r = self.ok("reader info", "reader", "info", uid="")
        info = r["reader"]
        chips = ", ".join(f"{x['chip']} over {x['bus']}" for x in info["readers"])
        self.reader = f"{r['board'] or info['board'] or info['mcu']}, {chips}, firmware {info['firmware']}"
        self.check("this build has firmware for the board", r["shipped_firmware"], "use -DOMNISPOOL_BUILD_FIRMWARE=ON")
        self.check("the reader has the shipped firmware", info["firmware"] == r["shipped_firmware"],
                   f"firmware {info['firmware']}, shipped {r['shipped_firmware']}: flash it (--flash)")
        nfc_v = any("15693" in x["rf"] for x in info["readers"])
        r = self.analysis()
        self.family = r["tag"]["family"]
        self.magic = r["tag"].get("magic") or []
        self.tag = r["tag"]["chip"]
        self.check("the tag is empty", r["content"] == "empty", f"holds {r['content']}: reset it first (tag reset)")
        details = r.get(self.family) or {}
        self.check("the tag is open", not details.get("password_protected") and not details.get("read_only")
                   and not details.get("locked"), details)
        parts = []
        if self.family == "classic":
            parts = ["openspool"]
            if r["tag"]["type"] == "MIFARE_1K" and r["tag"]["magic"] == ["gen2"] and self.dumps:
                parts.append("bambu")
            elif r["tag"]["type"] == "MIFARE_1K" and not r["tag"]["magic_checked"]:
                self.left.append("bambu (this reader does not look for magic tags)")
        elif r["tag"]["type"] in ("NTAG213", "NTAG215", "NTAG216"):
            parts = ["openspool", "tigertag"]
        elif (details.get("page_protection") or {}).get("conditions") == "00":  # ICODE SLIX2, open
            parts = ["openprinttag"]
        self.check(f"{self.tag} has a round", parts, "tag type without tests")
        if self.build:
            parts.append("protocol" if self.family == "type5" else "app")
        else:
            self.left.append("app (needs a serial port)")
            if self.settings:
                self.left.append("settings (needs a serial port)")
        n = sum(self.on_reader("tag", "info")[0] == 0 for _ in range(10))
        self.check("found 10 times out of 10", n == 10, n)
        if self.family != "type5":
            self.refused("OpenPrintTag", ("wrong_tag",) if nfc_v else ("not_supported",), "openprinttag", "read")
        else:
            self.refused("OpenSpool", ("wrong_tag",), "openspool", "read")
        return parts

    def refusals(self):
        """Write commands that must end before anything is written."""
        self.refused("another UID", ("tag_mismatch",), "openspool", "write", "--type", "PLA", "--brand", "X", "--color-hex",
                     "112233", "--min-temp", 200, "--max-temp", 220, uid=NOBODY)
        self.open_spool_write("PLA", "--protect", "password", "--password-stdin", name="a password every tag comes with",
                              stdin="FFFFFFFF\n", refused=("invalid_argument",))

    def run(self, parts, folder, endurance=0):
        self.data_file = folder / "data.json"
        steps = [(part, getattr(self, part)) for part in parts]
        formats = [part for part in parts if part in FORMATS]
        if endurance:
            steps.append((f"endurance ({endurance} times each)", lambda: self.endurance(endurance, formats)))
        for i, (part, run) in enumerate(steps):
            self.say(f" {part}")
            try:
                if i == 0:
                    self.refusals()  # only after the yes
                run()
            except (Failed, subprocess.TimeoutExpired, KeyError, TypeError, OSError) as error:
                self.say(f"  FAILED  {error if isinstance(error, Failed) else repr(error)}")
                self.left = [f"{name} (after the failure)" for name, _ in steps[i + 1:]] + self.left
                self.failed = part
                self.clean_up()
                return False
            except BaseException:  # Ctrl+C, too
                self.clean_up()
                raise
            self.passed.append(part)
        self.say(f"  written {'about ' if 'app' in parts else ''}{self.written} times")
        return True

    def summary(self):
        text = f"{self.reader}, {self.tag}: {', '.join(self.passed) or 'nothing passed'}"
        if self.failed:
            text += f"; FAILED: {self.failed}"
        return text + (f"; not run: {', '.join(self.left)}" if self.left else "")
