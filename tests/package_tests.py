#!/usr/bin/env python3
"""Checks a finished package: complete, starts alone, nothing of this computer in it.

    python3 tests/package_tests.py build/package/OmniSpool-0.0.1-linux-x86_64.tar.gz
"""
import json
import os
import pathlib
import re
import subprocess
import sys
import tarfile
import tempfile
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
TOOLS = {"esptool": ["version"], "avrdude": ["--version"], "dfu-util": ["--version"], "bossac": ["--help"]}
# Every Linux desktop has these
SYSTEM = re.compile(r"ld-linux|linux-vdso|lib(c|m|dl|rt|pthread|resolv|stdc\+\+|gcc_s|z|expat|dbus-1|EGL|GL|GLX|OpenGL|"
                    r"GLdispatch|X11|X11-xcb|xcb.*|xkbcommon.*|wayland-.*|fontconfig|freetype|harfbuzz|drm|gbm|udev|"
                    r"glib-2\.0|gobject-2\.0|gio-2\.0|gssapi_krb5)\.so")
failures = []


def check(what, problems):
    problems = list(problems)
    print(f"{'FAILED' if problems else 'ok':8}{what}" + "".join(f"\n          {p}" for p in problems[:10]), flush=True)
    failures.extend(problems)


def environment(home):
    """A new user without Qt, settings or keychain."""
    return {"PATH": "/usr/bin:/bin", "HOME": str(home), "LANG": "C.UTF-8", "OMNISPOOL_NO_KEYCHAIN": "1",
            "QT_QPA_PLATFORM": "offscreen", "XDG_RUNTIME_DIR": str(home)}


def run(env, *command):
    return subprocess.run([str(c) for c in command], env=env, capture_output=True, text=True, timeout=60,
                          stdin=subprocess.DEVNULL)


def differences(folder, original):
    """Files missing, too many or changed."""
    have, want = ({p.relative_to(f).as_posix(): p for p in f.rglob("*") if p.is_file()} for f in (folder, original))
    for name in sorted(have.keys() ^ want.keys()):
        yield f"{name} {'is missing' if name in want else 'does not belong here'}"
    yield from (f"{name} differs" for name in sorted(have.keys() & want.keys())
                if have[name].read_bytes() != want[name].read_bytes())


def answer(env, cli, *arguments):
    try:
        return json.loads(run(env, cli, "--json", *arguments).stdout)
    except ValueError:
        return {}


def libraries(package, env):
    """What the package's own files need and neither it nor every desktop has."""
    own = {p.name for p in package.rglob("*.so*")}
    for file in sorted(p for p in package.rglob("*") if p.is_file() and not p.is_symlink()):
        # Optional: load only with the desktop's libraries
        if {"libexec", "platformthemes", "platforminputcontexts"} & set(file.parts):
            continue
        with file.open("rb") as binary:
            if binary.read(4) != b"\x7fELF":
                continue
        needed = re.findall(r"\(NEEDED\).*\[(.+)\]", run(env, "readelf", "-dW", file).stdout)
        yield from (f"{file.name}: {name}" for name in needed if name not in own and not SYSTEM.match(name))
        for line in run(env, "ldd", file).stdout.splitlines():
            name, _, path = line.strip().partition(" => ")
            if "not found" in path or (name in own and not path.startswith(str(package))):
                yield f"{file.name}: {name} is {path}"


def window(env, program):
    """Starts and stays, with the package's own Qt."""
    with subprocess.Popen([str(program)], env=env, stderr=subprocess.PIPE, text=True) as process:
        time.sleep(5)
        if process.poll() is not None:
            yield f"ended with {process.returncode}: {process.stderr.read()[:500]}"
            return
        maps = pathlib.Path(f"/proc/{process.pid}/maps").read_text().splitlines()
        loaded = {line.split(None, 5)[-1] for line in maps}
        process.terminate()
        folder = str(program.parent.parent)
        yield from (f"uses {path}" for path in sorted(loaded) if "Qt6" in path and not path.startswith(folder))
        if text := process.stderr.read():
            yield f"says: {text[:500]}"


def local_paths(package):
    traces = [str(pathlib.Path.home()).encode(), str(ROOT).encode()]
    for file in package.rglob("*"):
        if file.is_file() and any(t in file.read_bytes() for t in traces):
            yield f"{file.relative_to(package)} names a folder of this computer"


def main():
    if len(sys.argv) != 2 or not sys.platform.startswith("linux"):
        sys.exit(__doc__ + "\nOnly for Linux so far.")
    with tempfile.TemporaryDirectory() as temporary:
        folder = pathlib.Path(temporary) / "Häuser & Spulen"  # no plain path
        folder.mkdir()
        with tarfile.open(sys.argv[1]) as archive:
            archive.extractall(folder, filter="data")
        package, = folder.iterdir()
        home = pathlib.Path(temporary) / "home"
        home.mkdir(mode=0o700)
        env = environment(home)
        shared, cli = package / "share" / "omnispool", package / "bin" / "omnispool-cli"
        check("firmware", differences(shared / "firmware", ROOT / "firmware" / "images"))
        known = {d.get("name") for d in answer(env, cli, "database", "status").get("result", {}).get("databases", [])}
        check("databases", sorted({"openspool", "openprinttag", "tigertag", "bambu"} - known))
        same = (shared / "data/originals/sources.json").read_bytes() == (ROOT / "data/sources.json").read_bytes()
        check("databases of this commit", [] if same else ["sources.json differs"])
        # Asks first; nothing is there to write to
        asked = answer(env, cli, "--port", "/dev/nowhere", "firmware", "flash", "--board", "esp32").get("code")
        check("firmware found", [] if asked == "declined" else [f"firmware flash says {asked}"])
        for tool, arguments in TOOLS.items():
            program = package / "libexec" / "omnispool" / tool / tool
            ended = run(env, program, *arguments) if program.is_file() else None
            check(tool, [] if ended and ended.returncode == 0 else [f"{ended and ended.stderr or 'missing'}"])
        texts = ("LICENSE", "THIRD_PARTY_NOTICES.md", "LGPL-3.0-only.txt")
        check("licenses", [t for t in texts if not (package / "share/doc/OmniSpool" / t).is_file()]
              + [f"{t}: no license" for t in TOOLS if not [*(package / "libexec/omnispool" / t).glob("[CL][OI][PC]*")]])
        check("libraries", libraries(package, env))
        check("window", window(env, package / "bin" / "OmniSpool"))
        check("no local paths", local_paths(package))
    sys.exit(bool(failures))


if __name__ == "__main__":
    main()
