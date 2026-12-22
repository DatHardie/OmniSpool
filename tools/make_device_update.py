#!/usr/bin/env python3
"""Files a display board loads as an update over Wi-Fi.

    python3 -I tools/make_device_update.py --key update-key.pem --out release/
    python3 -I tools/make_device_update.py --public update-key.pem

The first form reads firmware/images/OmniSpool-<board>.bin and writes
OmniSpool-<board>.ota (signed description) and OmniSpool-<board>.ota.bin
(the app part of the image). Attach both to the GitHub release.
The second form prints the public key for the firmware (OSD_UPDATE_KEY).
Needs the openssl program, 3.0 or newer. See docs/building.md.
"""
import argparse
import base64
import hashlib
import json
import pathlib
import struct
import subprocess
import sys
import tempfile

BOARD = "esp32s3_lcdwiki_es3c40p"
APP_START = 0x10000  # default_16MB.csv, app0
IMAGES = pathlib.Path(__file__).resolve().parent.parent / "firmware" / "images"


def app_part(image):
    """App image without padding, checked by its own hash."""
    app = image[APP_START:]
    if len(app) < 24 or app[0] != 0xE9 or app[23] != 1:
        sys.exit("No app image with a hash at 0x%X" % APP_START)
    end = 24
    for _ in range(app[1]):
        if end + 8 > len(app):
            sys.exit("The app image is cut off")
        end += 8 + struct.unpack_from("<I", app, end + 4)[0]
    end = (end // 16 + 1) * 16  # checksum in the last byte
    if end + 32 > len(app) or hashlib.sha256(app[:end]).digest() != app[end:end + 32]:
        sys.exit("The app image is damaged")
    return app[:end + 32]


def openssl(*args):
    try:
        return subprocess.run(["openssl", *args], check=True, stdout=subprocess.PIPE).stdout
    except FileNotFoundError:
        sys.exit("The openssl program is missing, 3.0 or newer is needed")
    except subprocess.CalledProcessError:
        sys.exit("openssl cannot use the key, see above")


def public_key(key):
    der = openssl("pkey", "-in", key, "-pubout", "-outform", "DER")
    if der[:12] != bytes.fromhex("302a300506032b6570032100") or len(der) != 44:
        sys.exit("Not an Ed25519 key")
    return der[12:]


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--board", default=BOARD)
    parser.add_argument("--image", type=pathlib.Path, help="instead of firmware/images/OmniSpool-<board>.bin")
    parser.add_argument("--version", type=int, help="firmware version of --image")
    parser.add_argument("--key", help="private key (PEM, Ed25519)")
    parser.add_argument("--new-public", metavar="HEX", help="the image changes to this public key")
    parser.add_argument("--out", type=pathlib.Path, default=pathlib.Path("."))
    parser.add_argument("--public", metavar="KEY", help="only print the public key of KEY")
    args = parser.parse_args()
    if args.public:
        print(public_key(args.public).hex())
        return
    if not args.key or bool(args.image) != bool(args.version):
        parser.error("--key is needed, and --version together with --image")
    image = args.image or IMAGES / ("OmniSpool-%s.bin" % args.board)
    try:
        version = args.version or json.loads((IMAGES / ("OmniSpool-%s.json" % args.board)).read_text())["fw"]
        app = app_part(image.read_bytes())
    except OSError as error:
        sys.exit("Cannot read %s: %s" % (error.filename, error.strerror))
    # Both are text in the image
    if args.board.encode() not in app:
        sys.exit("The image is not for the board %s" % args.board)
    public = (args.new_public or public_key(args.key).hex()).lower()
    if len(public) != 64 or public.encode() not in app.lower():
        sys.exit("The image does not contain the public key %s (OSD_UPDATE_KEY)" % public)
    text = json.dumps({"format": "omnispool-update/1", "board": args.board, "fw": version, "size": len(app),
                       "sha256": hashlib.sha256(app).hexdigest()}, separators=(",", ":")).encode()
    with tempfile.TemporaryDirectory() as folder:
        file = pathlib.Path(folder) / "text"
        file.write_bytes(text)
        signature = openssl("pkeyutl", "-sign", "-rawin", "-inkey", args.key, "-in", str(file))
    if len(signature) != 64:
        sys.exit("Not an Ed25519 key")
    args.out.mkdir(parents=True, exist_ok=True)
    base = args.out / ("OmniSpool-%s" % args.board)
    base.with_name(base.name + ".ota.bin").write_bytes(app)
    base.with_name(base.name + ".ota").write_bytes(text + b"\n" + base64.b64encode(signature) + b"\n")
    print("%s v%d, %d bytes" % (args.board, version, len(app)))


if __name__ == "__main__":
    main()
