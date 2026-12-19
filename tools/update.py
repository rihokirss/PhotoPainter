#!/usr/bin/env python3
"""Sign a PhotoPainter application, install it over the LAN and verify boot."""
import argparse
import hashlib
import http.client
import json
from pathlib import Path
import re
import subprocess
import time

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("host", nargs="?", default="photopainter.local")
parser.add_argument("--key", type=Path, default=Path.home()/".local/share/photopainter/update-key.pem")
parser.add_argument("--image", type=Path, default=root/".pio/build/photopainter/firmware.bin")
args = parser.parse_args()
image = args.image.read_bytes()
if not image.startswith(b"\xe9") or len(image) < 256:
    raise SystemExit("Invalid ESP application image")
if not args.key.is_file():
    raise SystemExit("Missing signing key")


def request(path, data=None, headers=None, timeout=10):
    conn = http.client.HTTPConnection(args.host, timeout=timeout)
    try:
        conn.request("GET" if data is None else "POST", path, data, headers or {})
        response = conn.getresponse()
        payload = response.read(4096)
        if response.status != 200:
            raise SystemExit(f"Frame returned HTTP {response.status}: {payload[:120]!r}")
        return payload
    finally:
        conn.close()


if json.loads(request("/api/status"))["busy"]:
    raise SystemExit("The frame is busy. Wait until it is idle.")
info = json.loads(request("/api/ota"))
if not re.fullmatch(r"[a-f0-9]{32}", info["nonce"]) or not info["next"] or len(image) > info["size"]:
    raise SystemExit("Invalid update challenge or application too large")
digest = hashlib.sha256(image).hexdigest()
message = f"{info['nonce']}.{len(image)}.{digest}".encode("ascii")
signature = subprocess.check_output(
    ["openssl", "dgst", "-sha256", "-sign", str(args.key)], input=message
)
print(f"Updating {args.host} from {info['slot']} to {info['next']} ({len(image)} bytes)", flush=True)
try:
    if request("/api/ota", image, {"X-Digest": digest, "X-Signature": signature.hex(),
                                    "Content-Type": "application/octet-stream"}, 185) != b"Verified":
        raise SystemExit("Unexpected OTA response")
except (OSError, http.client.HTTPException):
    print("Upload connection closed, checking boot without retrying the upload.", flush=True)
deadline = time.monotonic() + 70
while time.monotonic() < deadline:
    time.sleep(2)
    try:
        running = json.loads(request("/api/ota", timeout=5))
        if running["slot"] == info["next"] and running["elf"] == image[176:208].hex():
            print(f"Verified boot from {running['slot']}, build {running['elf'][:12]}")
            break
    except (OSError, http.client.HTTPException, ValueError):
        pass
else:
    raise SystemExit("New firmware boot was not confirmed")
