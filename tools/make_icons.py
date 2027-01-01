#!/usr/bin/env python3
"""Renders packaging/icons/*.svg to the PNG, ICO and ICNS files beside them.

Needs rsvg-convert (librsvg) and magick (ImageMagick).
"""
import pathlib
import struct
import subprocess
import tempfile

FOLDER = pathlib.Path(__file__).resolve().parent.parent / "packaging" / "icons"
SMALL = 32  # up to here the drawing with one wave
PNG = (16, 24, 32, 48, 64, 128, 256)
ICO = (16, 24, 32, 48, 256)
# Type, pixels: https://en.wikipedia.org/wiki/Apple_Icon_Image_format
ICNS = ((b"ic11", 32), (b"ic12", 64), (b"ic07", 128), (b"ic13", 256), (b"ic08", 256), (b"ic14", 512),
        (b"ic09", 512), (b"ic10", 1024))


def render(size, target, margin=0):
    """margin: share of the picture on each side, Apple wants some"""
    source = FOLDER / ("omnispool-small.svg" if size <= SMALL else "omnispool.svg")
    inner = round(size * (1 - 2 * margin))
    command = ["rsvg-convert", "-w", str(inner), "-h", str(inner), "-o", str(target), str(source)]
    if margin:
        command[1:1] = ["--page-width", str(size), "--page-height", str(size),
                        "--left", str((size - inner) // 2), "--top", str((size - inner) // 2)]
    subprocess.run(command, check=True)


def main():
    for size in PNG:
        render(size, FOLDER / f"omnispool-{size}.png")
    subprocess.run(["magick", *(str(FOLDER / f"omnispool-{size}.png") for size in ICO),
                    str(FOLDER / "omnispool.ico")], check=True)
    parts = []
    with tempfile.TemporaryDirectory() as folder:
        for kind, size in ICNS:
            file = pathlib.Path(folder) / f"{size}.png"
            # Apple: 824 of 1024; ours: 224 of 256
            render(size, file, (1 - 824 / 1024 * 256 / 224) / 2)
            data = file.read_bytes()
            parts.append(kind + struct.pack(">I", len(data) + 8) + data)
    body = b"".join(parts)
    (FOLDER / "omnispool.icns").write_bytes(b"icns" + struct.pack(">I", len(body) + 8) + body)


if __name__ == "__main__":
    main()
