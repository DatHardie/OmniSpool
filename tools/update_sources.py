#!/usr/bin/env python3
"""Moves the fixed commits in data/sources.json, makes data/openprinttag.json.

The build loads the databases themselves.
Here only a source with a "parser" is loaded:
the files with the endings in "extensions",
converted by tools/parsers/<parser>.py, which needs PyYAML.

Call from the project folder:
  python tools/update_sources.py                 data/openprinttag.json again
  python tools/update_sources.py --bump          newest commits first
  python tools/update_sources.py --bump --only bambu       only one source
  python tools/update_sources.py --source-dir openprinttag=PATH   use a local copy

GITHUB_TOKEN (optional) raises the API limit for --bump.
"""
import argparse
import datetime
import importlib.util
import json
import os
import re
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
    return data["sha"], data["commit"]["committer"]["date"]


def fetch(name, src):
    """Loads the fixed commit, unpacks matching files only."""
    target = CACHE / f"{name}-{src['commit']}"
    if (target / ".complete").exists():
        return target
    shutil.rmtree(target, ignore_errors=True)
    target.mkdir(parents=True)
    url = f"https://codeload.github.com/{src['repo']}/tar.gz/{src['commit']}"
    extensions = tuple(src["extensions"])
    print(f"[{name}] loading {url}")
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


def convert(src, src_dir, source):
    """The old file stays until the new one is complete."""
    out = ROOT / src["output"]
    part = out.with_name(out.name + ".tmp")
    try:
        stats = load_parser(src["parser"]).parse(src_dir, part, source)
        os.replace(part, out)
    finally:
        part.unlink(missing_ok=True)
    return stats


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--bump", action="store_true", help="move to the newest commit of 'ref'")
    ap.add_argument("--only", action="append", help="only this source")
    ap.add_argument("--source-dir", action="append", default=[], metavar="NAME=PATH",
                    help="local copy instead of the download")
    args = ap.parse_args(argv)
    if sys.version_info < (3, 12):
        ap.error("needs Python 3.12 or newer")

    sources = json.loads(SOURCES.read_text(encoding="utf-8"))
    if any("=" not in s for s in args.source_dir):
        ap.error("--source-dir needs NAME=PATH")
    local = dict(s.split("=", 1) for s in args.source_dir)
    names = args.only or list(sources)
    unknown = [n for n in names + list(local) if n not in sources]
    if unknown:
        ap.error(f"unknown source: {', '.join(unknown)}")
    if loaded := [n for n in local if "parser" not in sources[n]]:
        ap.error(f"loaded by the build: {', '.join(loaded)}")

    for name in names:
        src = sources[name]
        if args.bump and name not in local:
            sha, date = latest_commit(src["repo"], src["ref"])
            if sha != src["commit"]:
                print(f"[{name}] {src['commit'][:7]} -> {sha[:7]} ({date})")
            src["commit"], src["date"] = sha, date
        # It names the cache folder
        if name not in local and not re.fullmatch(r"[0-9a-f]{40}", str(src.get("commit"))):
            ap.error(f"{name}: commit is no SHA-1 in data/sources.json")
        if "parser" in src:
            src_dir = Path(local[name]) if name in local else fetch(name, src)
            # Local copy: commit unknown, date of now
            now = datetime.datetime.now(datetime.UTC).strftime("%Y-%m-%dT%H:%M:%SZ")
            used = src | {"commit": "", "date": now} if name in local else src
            stats = convert(src, src_dir, used)
            print(f"[{name}] {used['commit'][:7] or 'local'}: " + ", ".join(f"{k} {v}" for k, v in stats.items()))
        if args.bump:  # after each source, to match data/
            part = SOURCES.with_name(SOURCES.name + ".tmp")
            part.write_text(json.dumps(sources, indent=2) + "\n", encoding="utf-8")
            os.replace(part, SOURCES)
    return 0


if __name__ == "__main__":
    sys.exit(main())
