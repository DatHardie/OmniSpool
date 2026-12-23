#!/usr/bin/env python3
"""Files the boards load as an update over Wi-Fi.

    python3 -I tools/make_device_update.py --key update-key.pem --out release/
    python3 -I tools/make_device_update.py --public update-key.pem

The first form reads the images in firmware/images that contain the
public key and writes for each OmniSpool-<board>.ota (signed description)
and OmniSpool-<board>.ota.bin (the part of the image a running firmware
writes). Attach all of them to the GitHub release.
The second form prints the public key for the firmware
(OMNISPOOL_UPDATE_KEY).
Needs the openssl program, 3.0 or newer. See docs/building.md.
"""
import argparse
import getpass
import hashlib
import json
import os
import pathlib
import struct
import subprocess
import sys
import tempfile

IMAGES = pathlib.Path(__file__).resolve().parent.parent / "firmware" / "images"
PASS = "OMNISPOOL_UPDATE_PASSPHRASE"  # only for the openssl process


def app_part(board, image):
    """What the update function of the core takes, checked by its hash."""
    if board.startswith("esp8266"):
        if len(image) < 8 or image[0] != 0xE9:
            sys.exit("No firmware image of an ESP8266")
        return image  # boot loader included, as its updater wants it
    # First app partition of the table (gen_esp32part.py)
    start = 0
    for at in range(0x8000, 0x8C00, 32):
        if image[at:at + 2] != b"\xAA\x50":
            break
        if image[at + 2] == 0:
            start = struct.unpack_from("<I", image, at + 4)[0]
            break
    app = image[start:] if start else b""
    if len(app) < 24 or app[0] != 0xE9 or app[23] != 1:
        sys.exit("No app image with a hash in the image for %s" % board)
    end = 24
    for _ in range(app[1]):
        if end + 8 > len(app):
            sys.exit("The app image is cut off")
        end += 8 + struct.unpack_from("<I", app, end + 4)[0]
    end = (end // 16 + 1) * 16  # checksum in the last byte
    if end + 32 > len(app) or hashlib.sha256(app[:end]).digest() != app[end:end + 32]:
        sys.exit("The app image is damaged")
    return app[:end + 32]


class Key:
    """Private ECDSA P-256 key in a PEM file, passphrase asked once."""

    def __init__(self, path):
        self.path = str(path)
        self.env = dict(os.environ)
        try:
            encrypted = "ENCRYPTED" in pathlib.Path(path).read_text()
        except (OSError, UnicodeDecodeError) as error:
            sys.exit("Cannot read the key: %s" % error)
        if encrypted:
            self.env[PASS] = getpass.getpass("Passphrase of %s: " % path)
        self.args = ["-passin", "env:" + PASS] if encrypted else []
        der = self.openssl("pkey", "-in", self.path, "-pubout", "-outform", "DER")
        # SubjectPublicKeyInfo with the curve prime256v1
        if der[:26] != bytes.fromhex("3059301306072a8648ce3d020106082a8648ce3d030107034200") or len(der) != 91:
            sys.exit("Not an ECDSA P-256 key")
        self.public = der[26:].hex()

    def openssl(self, *args):
        try:
            return subprocess.run(["openssl", *args, *self.args], check=True, stdout=subprocess.PIPE,
                                  env=self.env).stdout
        except FileNotFoundError:
            sys.exit("The openssl program is missing, 3.0 or newer is needed")
        except subprocess.CalledProcessError:
            sys.exit("openssl cannot use the key, see above")

    def sign(self, text):
        """r and s, 32 bytes each."""
        with tempfile.TemporaryDirectory() as folder:
            file = pathlib.Path(folder) / "text"
            file.write_bytes(text)
            der = self.openssl("pkeyutl", "-sign", "-rawin", "-digest", "sha256", "-inkey", self.path, "-in", str(file))
        numbers, at = [], 2
        for _ in range(2):
            size = der[at + 1]
            numbers.append(int.from_bytes(der[at + 2:at + 2 + size], "big"))
            at += 2 + size
        if at != len(der):
            sys.exit("openssl gave an unknown signature")
        return b"".join(n.to_bytes(32, "big") for n in numbers)


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--board", help="only this one, e.g. esp32")
    parser.add_argument("--image", type=pathlib.Path, help="instead of firmware/images/OmniSpool-<board>.bin")
    parser.add_argument("--version", type=int, help="firmware version of --image")
    parser.add_argument("--key", help="private key (PEM, ECDSA P-256)")
    parser.add_argument("--new-public", metavar="HEX", help="the images change to this public key")
    parser.add_argument("--out", type=pathlib.Path, default=pathlib.Path("."))
    parser.add_argument("--public", metavar="KEY", help="only print the public key of KEY")
    args = parser.parse_args()
    if args.public:
        print(Key(args.public).public)
        return
    if not args.key or bool(args.image) != bool(args.version) or (args.image and not args.board):
        parser.error("--key is needed, and --board and --version together with --image")
    key = Key(args.key)
    public = (args.new_public or key.public).lower()
    if len(public) != 130 or not public.startswith("04"):
        sys.exit("--new-public is not a public key of ECDSA P-256")
    boards = [args.board] if args.board else sorted(
        file.stem.removeprefix("OmniSpool-") for file in IMAGES.glob("OmniSpool-esp*.json"))
    written = 0
    for board in boards:
        image = args.image or IMAGES / ("OmniSpool-%s.bin" % board)
        try:
            version = args.version or json.loads((IMAGES / ("OmniSpool-%s.json" % board)).read_text())["fw"]
            app = app_part(board, image.read_bytes())
        except OSError as error:
            sys.exit("Cannot read %s: %s" % (error.filename, error.strerror))
        # Both are text in the image
        if public.encode() not in app.lower():
            if args.board:
                sys.exit("The image does not contain the public key %s (OMNISPOOL_UPDATE_KEY)" % public)
            print("%s: no updates over Wi-Fi" % board)
            continue
        if board.encode() not in app:
            sys.exit("The image is not for the board %s" % board)
        text = ("omnispool-update/1\nboard=%s\nfw=%d\nsize=%d\nsha256=%s\n"
                % (board, version, len(app), hashlib.sha256(app).hexdigest())).encode()
        args.out.mkdir(parents=True, exist_ok=True)
        base = args.out / ("OmniSpool-%s" % board)
        base.with_name(base.name + ".ota.bin").write_bytes(app)
        base.with_name(base.name + ".ota").write_bytes(text + b"signature=" + key.sign(text).hex().encode() + b"\n")
        print("%s v%d, %d bytes" % (board, version, len(app)))
        written += 1
    if not written:
        sys.exit("No image contains the public key %s (OMNISPOOL_UPDATE_KEY)" % public)


if __name__ == "__main__":
    main()
