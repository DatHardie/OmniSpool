"""Bambu-Lab-RFID-Library -> data/bambu_dumps/ (<UID>.json + index.json).

Quelle:  <Material>/<Filamentname>/<Farbe>/[<UID-Ordner>/]*-dump.json
Ausgabe: <UID>.json = {"uid": "...", "blocks": ["hex32" x64]}
         index.json = {"materials": {MAT: {"NAME / FARBE": [UID, ...]}},
                       "meta": {UID: {"material", "name", "color"[, "source"]}}}

Doppelte UIDs: erster Fund in sortierter Reihenfolge zaehlt.
Eigene Scans der App (meta.source == "scan") bleiben erhalten,
alle anderen Dumps ohne Quelle werden entfernt.
"""
import json
import os
import re
from pathlib import Path

HEX32 = re.compile(r"[0-9A-Fa-f]{32}")
UID_RE = re.compile(r"[0-9A-Fa-f]{8,20}")


def read_dump(path):
    """(UID, 64 Bloecke) oder None bei ungueltigem Dump."""
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None
    if not isinstance(data, dict):
        return None
    uid = str((data.get("Card") or {}).get("UID") or "").upper()
    blocks = data.get("blocks")
    if not UID_RE.fullmatch(uid) or not isinstance(blocks, dict):
        return None
    out = []
    for i in range(64):
        b = blocks.get(str(i))
        if not isinstance(b, str) or not HEX32.fullmatch(b):
            return None
        out.append(b.upper())
    return uid, out


def write_if_changed(path, text):
    if path.exists() and path.read_text(encoding="utf-8") == text:
        return False
    path.write_text(text, encoding="utf-8", newline="\n")
    return True


def parse(src_dir, out_dir, source):
    src_dir, out_dir = Path(src_dir), Path(out_dir)
    out_dir.mkdir(parents=True, exist_ok=True)
    index_path = out_dir / "index.json"
    old_meta = json.loads(index_path.read_text(encoding="utf-8")).get("meta", {}) if index_path.exists() else {}

    materials, meta = {}, {}
    ok = skipped = dup = written = 0
    for root, dirs, files in os.walk(src_dir):
        dirs[:] = sorted(d for d in dirs if not d.startswith("."))
        rel = Path(root).relative_to(src_dir).parts
        if len(rel) < 3:  # Material/Name/Farbe fehlt
            continue
        for fn in sorted(files):
            if not fn.endswith("-dump.json"):
                continue
            res = read_dump(Path(root) / fn)
            if res is None:
                skipped += 1
                continue
            uid, blocks = res
            if uid in meta:
                dup += 1
                continue
            material, name, color = rel[:3]
            text = json.dumps({"uid": uid, "blocks": blocks}, separators=(",", ":"))
            written += write_if_changed(out_dir / f"{uid}.json", text)
            materials.setdefault(material, {}).setdefault(f"{name} / {color}", []).append(uid)
            meta[uid] = {"material": material, "name": name, "color": color}
            ok += 1

    if not ok:  # falscher Pfad oder neuer Aufbau: nichts loeschen
        raise ValueError(f"keine gueltigen Dumps in {src_dir} ({skipped} uebersprungen)")

    scans = 0
    for uid, m in old_meta.items():
        if m.get("source") != "scan" or uid in meta or not (out_dir / f"{uid}.json").exists():
            continue
        key = f"{m.get('name') or '(unknown)'} / {m.get('color', '')}"
        materials.setdefault(m.get("material", ""), {}).setdefault(key, []).append(uid)
        meta[uid] = m
        scans += 1

    removed = 0
    for f in out_dir.glob("*.json"):
        if f.name != "index.json" and f.stem not in meta:
            f.unlink()
            removed += 1

    write_if_changed(index_path, json.dumps({"materials": materials, "meta": meta}, separators=(",", ":")))
    return {
        "Dumps": ok,
        "neu/geaendert": written,
        "uebersprungen": skipped,
        "doppelt": dup,
        "eigene Scans": scans,
        "entfernt": removed,
        "Sorte/Farbe-Kombis": sum(len(c) for c in materials.values()),
    }
