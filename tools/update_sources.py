#!/usr/bin/env python3
"""Externe Datenquellen laden und nach data/ aufbereiten.

Die Quellen stehen mit festem Commit in data/sources.json. Je Quelle
wird das Archiv dieses Commits geladen (nur .json-Dateien, oder die
Endungen unter "extensions") und vom zugehoerigen Parser in
tools/parsers/<parser>.py umgewandelt. Der Parser "openprinttag"
braucht PyYAML.

Aufruf aus dem Projektordner:
  python tools/update_sources.py                 alle Quellen, fester Stand
  python tools/update_sources.py --bump          vorher auf neuesten Commit heben
  python tools/update_sources.py --only bambu    nur eine Quelle
  python tools/update_sources.py --source-dir bambu=PFAD   lokale Kopie nutzen

Umgebungsvariable GITHUB_TOKEN (optional) hebt das API-Limit fuer --bump.
"""
import argparse
import datetime
import importlib.util
import json
import os
import shutil
import sys
import tarfile
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SOURCES = ROOT / "data" / "sources.json"
CACHE = ROOT / ".cache" / "sources"
API = "https://api.github.com"


def http_get(url):
    headers = {"User-Agent": "OmniSpool-update-sources"}
    token = os.environ.get("GITHUB_TOKEN")
    if token and url.startswith(API):
        headers["Authorization"] = f"Bearer {token}"
    return urllib.request.urlopen(urllib.request.Request(url, headers=headers), timeout=300)


def latest_commit(repo, ref):
    with http_get(f"{API}/repos/{repo}/commits/{ref}") as r:
        data = json.load(r)
    return data["sha"], data["commit"]["committer"]["date"][:10]


def fetch(name, src):
    """Archiv des festen Commits laden, nur passende Endungen entpacken."""
    target = CACHE / f"{name}-{src['commit']}"
    if (target / ".complete").exists():
        return target
    shutil.rmtree(target, ignore_errors=True)
    target.mkdir(parents=True)
    url = f"https://codeload.github.com/{src['repo']}/tar.gz/{src['commit']}"
    extensions = tuple(src.get("extensions", [".json"]))
    print(f"[{name}] lade {url}")
    with http_get(url) as r, tarfile.open(fileobj=r, mode="r|gz") as tar:
        for member in tar:
            if not member.isfile() or not member.name.endswith(extensions):
                continue
            parts = member.name.split("/", 1)  # <repo>-<sha>/...
            if len(parts) < 2:
                continue
            member.name = parts[1]
            tar.extract(member, target, filter="data")
    (target / ".complete").write_text("")
    return target


def load_parser(name):
    path = ROOT / "tools" / "parsers" / f"{name}.py"
    spec = importlib.util.spec_from_file_location(f"omnispool_parser_{name}", path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--bump", action="store_true", help="auf neuesten Commit von 'ref' heben")
    ap.add_argument("--only", action="append", help="nur diese Quelle(n)")
    ap.add_argument("--source-dir", action="append", default=[], metavar="NAME=PFAD",
                    help="lokale Kopie statt Download")
    args = ap.parse_args(argv)

    sources = json.loads(SOURCES.read_text(encoding="utf-8"))
    if any("=" not in s for s in args.source_dir):
        ap.error("--source-dir erwartet NAME=PFAD")
    local = dict(s.split("=", 1) for s in args.source_dir)
    names = args.only or list(sources)
    unknown = [n for n in names + list(local) if n not in sources]
    if unknown:
        ap.error(f"unbekannte Quelle(n): {', '.join(unknown)}")

    for name in names:
        src = sources[name]
        if args.bump and name not in local:
            sha, date = latest_commit(src["repo"], src["ref"])
            if sha != src["commit"]:
                print(f"[{name}] {src['commit'][:7]} -> {sha[:7]} ({date})")
            src["commit"], src["date"] = sha, date
        src_dir = Path(local[name]) if name in local else fetch(name, src)
        # Lokale Kopie: Commit unbekannt, Datum heute
        used = src | {"commit": "", "date": datetime.date.today().isoformat()} if name in local else src
        stats = load_parser(src["parser"]).parse(src_dir, ROOT / src["output"], used)
        print(f"[{name}] {used['commit'][:7] or 'lokal'}: " + ", ".join(f"{k} {v}" for k, v in stats.items()))
        if args.bump:  # je Quelle, passend zu data/
            SOURCES.write_text(json.dumps(sources, indent=2) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main())
