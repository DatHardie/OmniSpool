#!/usr/bin/env python3
"""Checks a finished package: complete, starts alone, nothing of this computer in it.

    python3 tests/package_tests.py build/package/OmniSpool-0.0.1-linux-x86_64.tar.gz

Takes .tar.gz and .AppImage on Linux, .zip on Windows, .dmg on macOS. Needs Python 3.12.
"""
import json
import os
import pathlib
import platform
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import time
import zipfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
WINDOWS, MAC = sys.platform == "win32", sys.platform == "darwin"
TOOLS = {"esptool": ["version"], "avrdude": ["--version"], "dfu-util": ["--version"], "bossac": ["--help"]}
if MAC and platform.machine() == "arm64":
    del TOOLS["avrdude"]  # no release for it
TEXTS = ("LICENSE", "THIRD_PARTY_NOTICES.md", "LGPL-3.0-only.txt")
# Every Linux desktop has these
SYSTEM = re.compile(r"(ld-linux.*|linux-vdso|lib(c|m|dl|rt|pthread|resolv|stdc\+\+|gcc_s|z|expat|dbus-1|EGL|GL|GLX|OpenGL|"
                    r"X11|X11-xcb|xcb|xcb-glx|Xau|wayland-.*|fontconfig|freetype|drm|gbm|udev|glib-2\.0|gobject-2\.0|gthread-2\.0|"
                    r"gssapi_krb5|brotli.*|zstd))\.so")
failures = []


def check(what, problems):
    problems = list(problems)
    print(f"{'FAILED' if problems else 'ok':8}{what}" + "".join(f"\n          {p}" for p in problems[:20]), flush=True)
    failures.extend(problems)


class Package:
    """Where the files are, per system."""

    def __init__(self, folder):
        if MAC:
            self.top = next(folder.glob("*.app"))
            contents = self.top / "Contents"
            self.programs, self.shared, self.texts = contents / "MacOS", contents / "Resources", contents / "Resources/licenses"
            self.tool = lambda name: contents / "Helpers" / name
            self.tool_texts = lambda name: self.texts / name
        else:
            self.top, = folder.iterdir()
            if self.top.name == "squashfs-root":  # AppImage
                self.top /= "usr"
            self.programs = self.top if WINDOWS else self.top / "bin"
            self.shared = self.top if WINDOWS else self.top / "share/omnispool"
            self.texts = self.top / ("licenses" if WINDOWS else "share/doc/OmniSpool")
            tools = self.top if WINDOWS else self.top / "libexec/omnispool"
            self.tool = lambda name: tools / name / (name + ".exe" * WINDOWS)
            self.tool_texts = lambda name: tools / name
        self.app = self.programs / ("OmniSpool" + ".exe" * WINDOWS)
        self.cli = self.programs / ("omnispool-cli" + ".exe" * WINDOWS)


def unpack(archive, folder):
    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as file:
            file.extractall(folder)
    elif archive.suffix == ".dmg":
        mount = folder.parent / "mount"
        subprocess.run(["hdiutil", "attach", "-nobrowse", "-readonly", "-mountpoint", mount, archive], check=True,
                       stdout=subprocess.DEVNULL)
        try:
            subprocess.run(["ditto", mount / "OmniSpool.app", folder / "OmniSpool.app"], check=True)
        finally:
            subprocess.run(["hdiutil", "detach", "-force", mount], check=True, stdout=subprocess.DEVNULL)
    elif archive.suffix == ".AppImage":
        subprocess.run([archive, "--appimage-extract"], cwd=folder, check=True, stdout=subprocess.DEVNULL)
    else:
        with tarfile.open(archive) as file:
            file.extractall(folder, filter="data")
    return Package(folder)


def environment(home):
    """A new user without Qt, settings or keychain."""
    home.mkdir(mode=0o700)
    env = {"HOME": str(home), "OMNISPOOL_NO_KEYCHAIN": "1"}
    if WINDOWS:
        system = os.environ["SYSTEMROOT"]
        names = ("USERPROFILE", "APPDATA", "LOCALAPPDATA", "TEMP", "TMP")
        return env | dict.fromkeys(names, str(home)) | {"SYSTEMROOT": system, "PATH": system + r"\System32"}
    env |= {"PATH": "/usr/bin:/bin", "LANG": "C.UTF-8"}
    return env if MAC else env | {"XDG_RUNTIME_DIR": str(home), "QT_QPA_PLATFORM": "offscreen"}


def run(env, *command):
    return subprocess.run([str(c) for c in command], env=env, capture_output=True, text=True, encoding="utf-8",
                          errors="replace", timeout=120, stdin=subprocess.DEVNULL)


def differences(folder, original):
    """Files missing, too many or changed."""
    have, want = ({p.relative_to(f).as_posix(): p for p in f.rglob("*") if p.is_file()} for f in (folder, original))
    for name in sorted(have.keys() ^ want.keys()):
        yield f"{name} {'is missing' if name in want else 'does not belong here'}"
    yield from (f"{name} differs" for name in sorted(have.keys() & want.keys())
                if have[name].read_bytes() != want[name].read_bytes())


def answer(env, cli, *arguments):
    ended = run(env, cli, "--json", *arguments)
    try:
        return json.loads(ended.stdout)
    except ValueError:
        return {"code": f"{ended.returncode}: {ended.stderr[:300]}"}


def tools(package, env):
    for name, arguments in TOOLS.items():
        if not package.tool(name).is_file():
            yield f"{name} is missing"
            continue
        ended = run(env, package.tool(name), *arguments)
        if name not in (ended.stdout + ended.stderr).lower() and ended.returncode:
            yield f"{name} ended with {ended.returncode}: {ended.stderr[:300]}"


def licenses(package):
    yield from (f"{t} is missing" for t in TEXTS if not (package.texts / t).is_file())
    yield from (f"{t} has no license" for t in TOOLS
                if not [*package.tool_texts(t).glob("LICENSE*"), *package.tool_texts(t).glob("COPYING*")])


def libraries(package, env):
    """What the package's own files need and neither it nor every desktop has."""
    top = package.top
    own = {p.name for p in top.rglob("*.so*")}
    for file in sorted(p for p in top.rglob("*") if p.is_file() and not p.is_symlink()):
        # Optional: load only with the desktop's libraries
        if {"libexec", "platformthemes", "platforminputcontexts"} & set(file.parts):
            continue
        with file.open("rb") as binary:
            magic = binary.read(4)
        if MAC and magic in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe"):
            for line in run(env, "otool", "-L", file).stdout.splitlines():
                name = line.strip().split(" (")[0]
                if line.startswith("\t") and not name.startswith(("@", "/usr/lib/", "/System/")):
                    yield f"{file.name}: {name}"
        elif magic == b"\x7fELF":
            needed = re.findall(r"\(NEEDED\).*\[(.+)\]", run(env, "readelf", "-dW", file).stdout)
            yield from (f"{file.name}: {name}" for name in needed if name not in own and not SYSTEM.match(name))
    # Without a screen both end after loading everything
    for platform in ("xcb", "wayland") if sys.platform == "linux" else ():
        told = run(env | {"QT_QPA_PLATFORM": platform, "LD_DEBUG": "libs"}, package.app).stderr
        loaded = [pathlib.Path(path) for path in re.findall(r"calling init: (/.+)", told)]
        if not any(path.name == f"libq{platform}.so" for path in loaded):
            yield f"{platform} does not load"
        yield from (f"{platform}: uses {path}" for path in loaded if path.name in own and top not in path.parents)


def dlls(file):
    """Names a Windows program or library loads at its start."""
    data = file.read_bytes()
    number = lambda at, size=4: int.from_bytes(data[at:at + size], "little")
    header = number(0x3C)
    optional = header + 24
    first = optional + number(header + 20, 2)
    sections = [(number(s + 12), number(s + 16), number(s + 20))
                for s in range(first, first + 40 * number(header + 6, 2), 40)]
    at = lambda address: next(address - start + raw for start, size, raw in sections if start <= address < start + size)
    entry = at(number(optional + (112 if number(optional, 2) == 0x20B else 96) + 8))
    while name := number(entry + 12):
        yield data[at(name):].split(b"\0", 1)[0].decode()
        entry += 20


def missing_dlls(package):
    """Windows finds them beside the program or in its own folder."""
    system = pathlib.Path(os.environ["SYSTEMROOT"], "System32")
    for file in [*package.top.glob("*.exe"), *package.top.glob("*.dll"), *package.top.glob("plugins/*/*.dll")]:
        yield from (f"{file.name}: {name}" for name in dlls(file)
                    if not name.lower().startswith(("api-ms-", "ext-ms-"))
                    and not any((folder / name).is_file() for folder in (package.top, system)))


def window(env, package):
    """Starts and stays, on Linux with the package's own Qt."""
    with subprocess.Popen([str(package.app)], env=env, stderr=subprocess.PIPE, text=True) as process:
        time.sleep(8)
        if process.poll() is not None:
            yield f"ended with {process.returncode}: {process.stderr.read()[:500]}"
            return
        if sys.platform == "linux":
            maps = pathlib.Path(f"/proc/{process.pid}/maps").read_text().splitlines()
            loaded = {line.split(None, 5)[-1] for line in maps}
            yield from (f"uses {path}" for path in sorted(loaded)
                        if "Qt6" in path and not path.startswith(str(package.top)))
        process.terminate()
        text = [line for line in process.stderr.read().splitlines() if line and "propagateSizeHints" not in line]
        if text:  # offscreen always names that one
            yield f"says: {' '.join(text)[:500]}"


def local_paths(package):
    folders = {str(f) for f in (pathlib.Path.home(), ROOT)}
    traces = [t.encode() for f in folders for t in {f + os.sep, f.replace("\\", "/") + "/"}]
    for file in package.top.rglob("*"):
        if file.is_file() and any(t in file.read_bytes() for t in traces):
            yield f"{file.relative_to(package.top)} names a folder of this computer"


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    temporary = pathlib.Path(tempfile.mkdtemp())
    try:
        folder = temporary / "Häuser & Spulen"  # no plain path
        folder.mkdir()
        package = unpack(pathlib.Path(sys.argv[1]).resolve(), folder)
        env = environment(temporary / "home")
        check("firmware", differences(package.shared / "firmware", ROOT / "firmware" / "images"))
        status = answer(env, package.cli, "database", "status")
        known = {d.get("name") for d in status.get("result", {}).get("databases", [])}
        check("databases", sorted({"openspool", "openprinttag", "tigertag", "bambu"} - known) + [*filter(None, [status.get("code")])])
        same = json.loads((package.shared / "data/originals/sources.json").read_text("utf-8")) \
            == json.loads((ROOT / "data/sources.json").read_text("utf-8"))
        check("databases of this commit", [] if same else ["sources.json differs"])
        # Asks first; nothing is there to write to
        asked = answer(env, package.cli, "--port", "nowhere", "firmware", "flash", "--board", "esp32").get("code")
        check("firmware found", [] if asked == "declined" else [f"firmware flash says {asked}"])
        check("tools", tools(package, env))
        check("licenses", licenses(package))
        check("libraries", missing_dlls(package) if WINDOWS else libraries(package, env))
        check("window", window(env, package))
        check("no local paths", local_paths(package))
    finally:
        shutil.rmtree(temporary, ignore_errors=True)
    sys.exit(bool(failures))


if __name__ == "__main__":
    main()
