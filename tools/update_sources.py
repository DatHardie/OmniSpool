#!/usr/bin/env python3
"""Loads the external data sources, converts them into data/.

data/sources.json names each source with a fixed commit.
Its archive is loaded (only .json files,
or the endings in "extensions"),
then converted by tools/parsers/<parser>.py.
The parsers "openprinttag" and "openprinttagdb" need PyYAML.

Call from the project folder:
  python tools/update_sources.py                 all sources, fixed commits
  python tools/update_sources.py --bump          newest commits first
  python tools/update_sources.py --only bambu    only one source
  python tools/update_sources.py --source-dir bambu=PATH   use a local copy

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
    extensions = tuple(src.get("extensions", [".json"]))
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


def remove(path):
    if path.is_dir():
        shutil.rmtree(path)
    else:
        path.unlink(missing_ok=True)


def convert(src, src_dir, source):
    """The old data stays until the new data is complete."""
    out = ROOT / src["output"]
    part, old = (out.with_name(out.name + end) for end in (".tmp", ".old"))
    if old.exists() and not out.exists():  # stopped between the two renames
        os.replace(old, out)
    remove(part)
    try:
        if out.exists():  # parsers compare with it
            (shutil.copytree if out.is_dir() else shutil.copyfile)(out, part)
        stats = load_parser(src["parser"]).parse(src_dir, part, source)
        remove(old)
        if out.is_dir():  # only a file is replaced at once
            os.replace(out, old)
        os.replace(part, out)
        remove(old)
    finally:
        remove(part)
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
