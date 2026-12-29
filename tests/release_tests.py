"""Everything to run before a release: docs/development.md#before-a-release."""
import argparse
import hashlib
import json
import os
import random
import re
import shutil
import stat
import struct
import subprocess
import sys
import tempfile
import urllib.error
import urllib.request
from pathlib import Path

sys.dont_write_bytecode = True
from release_round import Cli, Failed, Round, writes  # noqa: E402

ROOT = Path(__file__).resolve().parent.parent
# Databases beside the program, their names in data/sources.json
DATABASES = {"openspool": "spoolmandb", "openprinttag": "openprinttagdb", "tigertag": "tigertag", "bambu": "bambu"}
INDEX_HEAD = struct.Struct("<8s16s20s20s7I")  # IndexHead in OscOriginals.h
EXE = ".exe" if os.name == "nt" else ""
MARK = ".release-tests"  # only a folder with it is replaced
NOTE = "OmniSpool release test"
results = []


def result(name, state, text=""):
    results.append((name, state, text))
    print(f"{state:8} {name}{': ' + text if text else ''}", flush=True)


def step(name, *command, env=None):
    """One program with its output in a file; tells whether it worked."""
    log = OUT / f"{name}.txt"
    print(f"         {name} ...", flush=True)
    with log.open("wb") as file:
        code = subprocess.run([str(c) for c in command], stdout=file, stderr=subprocess.STDOUT, env=env).returncode
    if code:
        result(name, "FAILED", f"exit code {code}, see {log}")
        return None
    return log.read_text(encoding="utf-8", errors="replace")


# -- parts that need nothing ----------------------------------------------------


def build(options):
    """A fresh clone builds without any help."""
    head = subprocess.run(["git", "-C", ROOT, "rev-parse", "HEAD"], capture_output=True, text=True).stdout.strip()
    changes = subprocess.run(["git", "-C", ROOT, "status", "--porcelain", "--untracked-files=no"], capture_output=True,
                             text=True).stdout.strip()
    if not head or changes:
        result("source", "FAILED", "commit first: a release is built from the last commit" if head else "no Git repository")
        return False
    source = OUT / "source"
    if step("clone", "git", "clone", "--quiet", "--no-hardlinks", ROOT, source) is None:
        return False
    defines = [f"-D{d}" for d in options.define]
    text = step("configure", "cmake", "-S", source, "-B", OUT / "build", *defines)
    if text is None or step("build", "cmake", "--build", OUT / "build", "-j", options.jobs) is None:
        return False
    # Warnings of the project's CMake files, optional libraries
    missing = re.findall(r"^  (OmniSpool: .*)", text, re.M) + re.findall(r"^-- (OmniSpool: no .*)", text, re.M)
    result("build", "ok", f"commit {head[:7]}" + (f"; {'; '.join(missing)}" if missing else ""))
    return True


def read_database(folder, kind):
    """Commit of a complete database, and its dumps by UID (Bambu Lab only)."""
    index, data = ((folder / f"{kind}.{end}").read_bytes() for end in ("index", "data"))
    magic, data_id, _, commit, complete, used, _, folders, _, files, uids = INDEX_HEAD.unpack_from(index)
    table = INDEX_HEAD.size + folders + files
    end = table + 8 * uids
    fits = magic == b"OSINDEX1" and data[:24] == b"OSFILES1" + data_id and len(data) >= used
    if not (fits and complete and index[end:end + 20] == hashlib.sha1(index[:end]).digest()):
        raise ValueError("damaged or not complete")
    dumps = {}
    for uid, at in struct.iter_unpack("<II", index[table:end]):
        dumps.setdefault(f"{uid:08X}", data[at:at + 1024])  # twice: the first counts
    return commit.hex(), dumps


def databases(folder):
    """The build has loaded what data/sources.json names. Returns the dumps, or None."""
    sources = json.loads((ROOT / "data" / "sources.json").read_text(encoding="utf-8"))
    wrong = []
    for kind, source in DATABASES.items():
        try:
            commit, dumps = read_database(folder / "data" / "originals", kind)
            if commit != sources[source]["commit"]:
                wrong.append(f"{kind} (another commit)")
        except FileNotFoundError:
            wrong.append(f"{kind} (missing)")
        except (OSError, ValueError, struct.error) as error:
            wrong.append(f"{kind} ({error})")
    if wrong:
        result("databases", "FAILED", f"{', '.join(wrong)}; build again with internet access")
        return None
    result("databases", "ok")
    return dumps  # of the last one


def plain_env():
    """The shell's variables without those of OmniSpool."""
    return {k: v for k, v in os.environ.items() if not k.startswith("OMNISPOOL_")}


def tests(options, folder):
    text = step("tests", "ctest", "--test-dir", folder, "--output-on-failure", "--no-tests=error", "-j", options.jobs,
                env=plain_env())
    if text is not None:
        result("tests", "ok", next((line for line in text.splitlines() if "% tests passed" in line), ""))


def firmware(options):
    """The firmware of every board whose Arduino core is installed."""
    def left_out(why):
        result("firmware", "not run", why)
        result("images", "not run", why)

    if not shutil.which("arduino-cli"):
        return left_out("no arduino-cli")
    folder = OUT / "firmware"
    source = ROOT if options.build else OUT / "source"
    text = step("firmware-configure", "cmake", "-S", source, "-B", folder, "-DOMNISPOOL_BUILD_FIRMWARE=ON",
                *[f"-D{d}" for d in options.define])
    if text is None:
        return left_out("configuring failed")
    if "reader firmware is built with" not in text:
        return left_out("no Arduino core")
    if step("firmware", "cmake", "--build", folder, "--target", "omnispool_firmware", "-j", min(options.jobs, 4)) is None:
        return result("images", "not run", "no firmware")
    # A firmware not compiling only warns there
    tried = {p.name.removesuffix("-sketch") for p in (folder / "firmware-build").glob("*-sketch")}
    built = {p.stem for p in (folder / "firmware-build").glob("*.stamp")}
    boards = set(re.findall(r"^\s+(\w+) \w+:\w+:\S+$", (source / "cmake" / "firmware.cmake").read_text(encoding="utf-8"), re.M))
    left = f"; not built here: {', '.join(sorted(boards - tried))}" if boards - tried else ""
    if not built or tried - built:
        result("firmware", "FAILED", f"{', '.join(sorted(tried - built))}, see {OUT / 'firmware.txt'}{left}")
    else:
        result("firmware", "ok", f"{len(built)} of {len(boards)} boards{left}")
    return images(source / "firmware" / "images", folder / "firmware-build" / "ship", text)


def images(shipped, built, configured, system=sys.platform):
    """firmware/images comes from these sources, byte for byte."""
    # ESP32 images name the system
    if system != "linux":
        return result("images", "not run", "the shipped ones are built on Linux")
    # Another core makes another image
    cores = re.findall(r"OmniSpool:\s+core\s+(\S+)\s+is\s+(\S+),\s+firmware/images\s+was\s+built\s+with\s+([^\s:]+)", configured)
    if cores:
        return result("images", "not run", ", ".join(f"core {core} is {here}, not {then}" for core, here, then in cores))
    files = sorted(shipped.glob("OmniSpool-*"))
    boards = {p.stem for p in files}
    lacking = boards - {p.stem for p in built.glob("OmniSpool-*")}
    if lacking or not files:
        return result("images", "not run", f"not built here: {', '.join(sorted(lacking))}" if files else "none shipped")

    def same(file):
        other = built / file.name
        if not other.exists():
            return False
        if file.suffix == ".json":  # the line end depends on the system
            return json.loads(file.read_bytes()) == json.loads(other.read_bytes())
        return file.read_bytes() == other.read_bytes()

    other = [p.name for p in files if not same(p)]
    if other:
        return result("images", "FAILED", f"not from these sources: {', '.join(other)}")
    return result("images", "ok", f"{len(boards)} boards")


# -- parts that need something ----------------------------------------------------


def keychain(folder):
    env = dict(plain_env(), OMNISPOOL_TEST_KEYCHAIN="1")
    text = step("keychain", "ctest", "--test-dir", folder, "-R", "^tst_keychain$", "-V", "--no-tests=error", env=env)
    if text is not None:
        skipped = "SKIP  " in text
        result("keychain", "FAILED" if skipped else "ok", "this build has no QtKeychain" if skipped else "")


class Spoolman:
    """Test data on a server that has nothing else."""

    def __init__(self, url):
        self.url = url.rstrip("/")
        self.made = []

    def call(self, method, path, body=None):
        request = urllib.request.Request(f"{self.url}/api/v1/{path}", method=method,
                                         data=None if body is None else json.dumps(body).encode(),
                                         headers={"Content-Type": "application/json"})
        with urllib.request.urlopen(request, timeout=20) as reply:
            return json.loads(reply.read() or b"null")

    def is_empty(self):
        return not any(self.call("GET", f"{kind}?{query}") for kind, query in
                       (("spool", "allow_archived=true"), ("filament", ""), ("vendor", "")))

    def make(self, kind, **body):
        number = self.call("POST", kind, dict(body, comment=NOTE))["id"]
        self.made.append(f"{kind}/{number}")
        return number

    def remove(self):
        while self.made:
            self.call("DELETE", self.made.pop())


def spoolman(cli, url, reader):
    name = f"Spoolman {url}"
    print(name, flush=True)
    server = Spoolman(url)
    try:
        if not server.is_empty():
            return result(name, "FAILED", "this server has data; use an empty one, nothing was written")
        vendor = server.make("vendor", name="Test")
        filament = server.make("filament", vendor_id=vendor, name="Red", material="PLA", density=1.24, diameter=1.75,
                               color_hex="FF0000")
        first, second = (server.make("spool", filament_id=filament) for _ in range(2))
        try:
            version = spoolman_steps(cli, url, first, second, reader)
        finally:
            server.remove()
    except (Failed, subprocess.TimeoutExpired, OSError, KeyError, TypeError, ValueError) as error:
        return result(name, "FAILED", str(error) if isinstance(error, Failed) else repr(error))
    return result(name, "ok", version)


def spoolman_steps(cli, url, first, second, reader):
    uid = "04A1B2C3D4E5F6"

    def ask(name, want, *args, server=url, tag=("--uid", uid)):
        named = tag if args[0] in ("link", "find") else ()
        code, answer = cli("spoolman", *args, "--server", server, "--user", "", *named)
        if (answer.get("code") or "ok") != want or (code == 0) != (want == "ok"):
            raise Failed(f"{name}: {str(answer)[:300]}")
        print(f"  ok  {name}", flush=True)
        return answer.get("result", {})

    def is_true(name, good, seen):
        if not good:
            raise Failed(f"{name}: {seen}")

    info = ask("check", "ok", "check")
    version = f"version {info['version']}"
    if not info["tags_supported"]:
        ask("link on a server without tags", "too_old", "link", "--spool", first)
        return version + ", too old for tags: refused"
    ask("no server there", "network", "check", server="http://127.0.0.1:9")
    is_true("both spools", {s["id"] for s in ask("list", "ok", "list")["spools"]} == {first, second}, "list")
    is_true("not linked", ask("find nothing", "ok", "find")["spool"] is None, "find")
    ask("link to a spool that is not there", "not_found", "link", "--spool", 99999)
    ask("link", "ok", "link", "--spool", first)
    is_true("linked", ask("find", "ok", "find")["spool"]["id"] == first, "find")
    ask("move unconfirmed", "declined", "link", "--spool", second)
    is_true("moved", ask("move", "ok", "link", "--spool", second, "--confirm", "spoolman-move")["moved_from"]
            == {"spool_id": first}, "move")
    is_true("moved", ask("find it there", "ok", "find")["spool"]["id"] == second, "find")
    ask("unlink a spool without tag", "not_linked", "unlink", "--spool", first)
    ask("unlink unconfirmed", "declined", "unlink", "--spool", second)
    ask("unlink", "ok", "unlink", "--spool", second, "--confirm", "spoolman-unlink")
    is_true("not linked", ask("find nothing again", "ok", "find")["spool"] is None, "find")
    if reader:
        port, tag = reader
        ask("link the tag on the reader", "ok", "link", "--spool", first, tag=("--port", port))
        r = ask("find the tag on the reader", "ok", "find", tag=("--port", port))
        is_true("the same tag", r["uid"] == tag and r["spool"]["id"] == first, r)
    return version


def ask(text):
    try:
        return input(text)
    except EOFError:
        return ""


def own_cli(folder, scratch):
    """omnispool-cli with firmware, data and tools of this build, whatever the shell names."""
    cli = Cli(folder / f"omnispool-cli{EXE}", scratch, plain_env())
    cli.env.update(OMNISPOOL_FIRMWARE_DIR=str(folder / "firmware"),
                   OMNISPOOL_SHIPPED_ORIGINALS_DIR=str(folder / "data" / "originals"))
    return cli


def can_be_cloned(dump):
    """Access bits of all sectors are valid; the program refuses others."""
    return all(b6 & 15 == ~b7 >> 4 & 15 and b6 >> 4 == ~b8 & 15 and b7 & 15 == ~b8 >> 4 & 15
               for b6, b7, b8 in (dump[at:at + 3] for at in range(3 * 16 + 6, len(dump), 4 * 16)))


def readers(options, cli, folder, scratch, dumps):
    """One round per --reader, one after the other. Returns the tags still on their readers."""
    dumps = [uid for uid, dump in dumps.items() if can_be_cloned(dump)]
    random.shuffle(dumps)
    good, flashed = {}, set()
    for port, uid in options.reader:
        name = f"{port} with {uid}"
        print(name, flush=True)
        good.pop(port, None)  # another tag now
        one = Round(cli, port, uid, dumps, lambda text: print(text, flush=True))
        # The app window needs a serial port
        one.build = None if port.startswith("wifi") else folder
        one.app_log = OUT / f"app-{uid}.txt"
        one.settings = options.settings
        try:
            if options.flash and port not in flashed:
                code, answer = cli("--port", port, "firmware", "flash", "--confirm", "firmware-flash", timeout=900)
                if code or not answer["result"]["verified"]:
                    result(name, "FAILED", f"firmware flash: {str(answer)[:300]}")
                    continue
                print("  ok  flash the shipped firmware", flush=True)
                flashed.add(port)
            left_out = False
            while not options.yes and not left_out:
                answer = cli("--port", port, "--uid", uid, "tag", "info")[1]
                if answer.get("code") not in ("no_tag", "tag_mismatch"):
                    break
                print(f"  {answer.get('message')}", flush=True)
                text = f"  Place the tag {uid} on this reader, then press Enter; q leaves it out. "
                left_out = ask(text).strip().lower() == "q"
            if left_out:
                result(name, "not run", "left out")
                continue
            try:
                parts = one.look()
            except (Failed, KeyError, TypeError) as error:
                result(name, "FAILED", f"nothing written. {error if isinstance(error, Failed) else repr(error)}")
                continue
            count = " or ".join(map(str, writes(parts, options.endurance)))
            print(f"  {one.tag}: {', '.join(parts)}. This writes the tag about {count} times and leaves it empty.",
                  flush=True)
            if not options.yes and ask("  Type yes to start: ").strip().lower() != "yes":
                result(name, "not run", "declined")
                continue
            done = one.run(parts, scratch, options.endurance)
            result(name, "ok" if done else "FAILED", one.summary())
            if done:
                good[port] = uid
        except (subprocess.TimeoutExpired, OSError, KeyError, TypeError, ValueError) as error:
            result(name, "FAILED", repr(error))
    return list(good.items())


def main():
    def reader(text):
        port, _, uid = text.rpartition("=")
        uid = "".join(c for c in uid if c not in " :-").upper()
        if not port or len(uid) not in (8, 14, 16, 20) or not set(uid) <= set("0123456789ABCDEF"):
            raise argparse.ArgumentTypeError("PORT=UID, e.g. /dev/ttyUSB0=04A1B2C3D4E5F6")
        return port, uid

    def count(text):
        if not text.isdecimal() or not 0 < int(text) <= 10000:
            raise argparse.ArgumentTypeError("1 to 10000")
        return int(text)

    p = argparse.ArgumentParser(description="Tests before a release. Without options: a fresh clone is built and tested, "
                                            "and the firmware of all boards with an installed Arduino core is built.")
    p.add_argument("--reader", metavar="PORT=UID", type=reader, action="append", default=[],
                   help="a connected reader and the empty tag on it, which is WRITTEN; repeatable, also for other tags on "
                        "the same reader")
    p.add_argument("--flash", action="store_true", help="flash the shipped firmware on these readers first")
    p.add_argument("--settings", action="store_true",
                   help="also try other reader settings; this drives the pins they name on the board")
    p.add_argument("--endurance", metavar="N", type=count, default=0, help="also every format a tag holds N times in random order: write, read back, reset")
    p.add_argument("--spoolman", metavar="URL", action="append", default=[], help="an EMPTY test server; repeatable")
    p.add_argument("--keychain", action="store_true", help="store, read and delete an entry in the system keychain")
    p.add_argument("--build", metavar="FOLDER", type=Path, help="use this build, no fresh clone")
    p.add_argument("--skip", choices=("tests", "firmware"), action="append", default=[],
                   help="leave this part out; repeatable")
    p.add_argument("--output", metavar="FOLDER", type=Path, default=ROOT / "build-release",
                   help="for the clone, the build and all results; emptied first (default: build-release)")
    p.add_argument("-D", dest="define", metavar="NAME=VALUE", action="append", default=[], help="for CMake")
    p.add_argument("-j", "--jobs", type=count, default=os.cpu_count() or 2,
                   help="build and test jobs at once, at most 4 for the firmware (default: all cores)")
    p.add_argument("--yes", action="store_true", help="write the tags without asking")
    if sys.version_info < (3, 12):
        p.error("needs Python 3.12 or newer")
    options = p.parse_args()
    # The Python running this, not CMake's first find
    options.define.insert(0, f"Python3_EXECUTABLE={Path(sys.executable).as_posix()}")
    if not options.reader and (options.flash or options.settings or options.endurance):
        p.error("--flash, --settings and --endurance need --reader")
    if options.reader and not options.yes and not sys.stdin.isatty():
        p.error("--reader asks before it writes; without a terminal it needs --yes")

    global OUT
    OUT = options.output.resolve()
    if options.build and OUT in (options.build.resolve(), *options.build.resolve().parents):
        p.error(f"--build lies in {OUT}, which is emptied first")
    if OUT.exists() and any(OUT.iterdir()):
        if not (OUT / MARK).exists():
            p.error(f"{OUT} is not from an earlier run")
        # Git's files are read-only: Windows keeps them otherwise
        shutil.rmtree(OUT, onexc=lambda function, path, _: (os.chmod(path, stat.S_IWRITE), function(path)))
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / MARK).touch()

    folder = options.build.resolve() if options.build else OUT / "build"
    if options.build:
        result("build", "not run", f"used {folder}")
    if options.build or build(options):
        dumps = databases(folder)
        if "tests" in options.skip:
            result("tests", "not run", "skipped")
        else:
            tests(options, folder)
        if "firmware" in options.skip:
            result("firmware", "not run", "skipped")
            result("images", "not run", "skipped")
        else:
            firmware(options)
        with tempfile.TemporaryDirectory(dir=OUT) as scratch:
            cli = own_cli(folder, Path(scratch))
            good = []
            if dumps:
                good = readers(options, cli, folder, Path(scratch), dumps)
            else:
                for port, uid in options.reader:
                    result(f"{port} with {uid}", "not run", "no databases")
            for url in options.spoolman:
                spoolman(cli, url, good[0] if good else None)
        if options.keychain:
            keychain(folder)
    else:
        for name in ("databases", "tests", "firmware", "images", *(f"{p} with {u}" for p, u in options.reader),
                     *(f"Spoolman {url}" for url in options.spoolman), *(["keychain"] if options.keychain else [])):
            result(name, "not run", "no build")
    for name, given in (("readers", options.reader), ("settings", options.settings), ("endurance", options.endurance),
                        ("Spoolman", options.spoolman), ("keychain", options.keychain)):
        if not given:
            result(name, "not run", f"--{'reader' if name == 'readers' else name.lower()}")

    print("\nSummary")
    lines = [f"{state:8} {name}{': ' + text if text else ''}" for name, state, text in results]
    print("\n".join(lines))
    (OUT / "summary.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    return 1 if any(state == "FAILED" for _, state, _ in results) else 0


if __name__ == "__main__":
    try:
        sys.exit(main())
    except KeyboardInterrupt:
        sys.exit(130)
