"""Sign an ESP8266 BallClock image with a private release key kept outside Git."""
import argparse
from pathlib import Path
import struct
from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import padding, rsa

parser = argparse.ArgumentParser()
parser.add_argument("key", type=Path)
parser.add_argument("--init", action="store_true")
parser.add_argument("--image", type=Path)
parser.add_argument("--output", type=Path)
args = parser.parse_args()
header = Path(__file__).resolve().parents[1] / "src/ota_public.h"
if args.init:
    if header.exists():
        parser.error("Public key already provisioned")
    key = rsa.generate_private_key(public_exponent=65537, key_size=2048)
    with args.key.open("xb") as file:
        file.write(key.private_bytes(serialization.Encoding.PEM,
            serialization.PrivateFormat.PKCS8, serialization.NoEncryption()))
else:
    key = serialization.load_pem_private_key(args.key.read_bytes(), password=None)
pem = key.public_key().public_bytes(serialization.Encoding.PEM,
    serialization.PublicFormat.SubjectPublicKeyInfo).decode()
if args.init:
    header.write_text('#pragma once\nstatic const char OTA_KEY[] PROGMEM = R"KEY(' + pem + ')KEY";\n')
else:
    if pem not in header.read_text():
        parser.error("Release key differs from embedded key")
    image = args.image.read_bytes()
    if not image.startswith(b"\xe9") or len(image) < 4096 or len(image) > 1044464:
        parser.error("Invalid image for BallClock D1 mini")
    signature = key.sign(image, padding.PKCS1v15(), hashes.SHA256())
    key.public_key().verify(signature, image, padding.PKCS1v15(), hashes.SHA256())
    args.output.write_bytes(image + signature + struct.pack("<I", len(signature)))
