#!/usr/bin/env python3
"""Build a signed PhotoPainter release locally, optionally publish it with gh."""
import argparse
import hashlib
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parents[1]
REPO = "rihokirss/PhotoPainter"
OUT = ROOT / ".pio" / "release"


def run(*cmd, data=None):
    return subprocess.check_output(cmd, cwd=ROOT, input=data).strip()


def package(image, version, key, public, folder):
    binary = image.read_bytes()
    marker = f"PhotoPainter-S3/v{version}".encode()
    if not (256 <= len(binary) <= 0x270000 and binary[0] == 0xE9 and marker + b"\0" in binary):
        raise ValueError("Check the application version and OTA slot size")
    if public.read_bytes().strip() not in binary:
        raise ValueError("Firmware does not contain the expected signing key")
    if re.search(rb"-----BEGIN (?:EC |RSA |OPENSSH )?PRIVATE KEY-----\s+[A-Za-z0-9+/]{20,}|sk-[A-Za-z0-9_-]{30,}", binary):
        raise ValueError("Possible secret in application")
    digest = hashlib.sha256(binary).hexdigest()
    message = marker + f" {len(binary)} {digest}\n".encode()
    signature = subprocess.check_output(["openssl", "dgst", "-sha256", "-sign", key], input=message)
    folder.mkdir(parents=True, exist_ok=True)
    sig = folder / "signature.der"
    sig.write_bytes(signature)
    run("openssl", "dgst", "-sha256", "-verify", public, "-signature", sig, data=message)
    sig.unlink()
    manifest = folder / "photopainter.manifest"
    manifest.write_bytes(message + signature.hex().encode())
    firmware = folder / "photopainter.bin"
    firmware.write_bytes(binary)
    print(f"v{version}, {len(binary)} bytes, SHA-256 {digest}", flush=True)
    return manifest, firmware


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--publish", action="store_true", help="Publish the pushed main commit on GitHub")
    parser.add_argument("--notes", help="Release notes in Estonian")
    parser.add_argument("--key", type=Path, default=Path.home()/".local/share/photopainter/update-key.pem")
    args = parser.parse_args()
    version = re.search(r'^#define PAINTER_VERSION "([0-9.]+)"$', (ROOT/"src/release.h").read_text(), re.M)[1]
    if not re.fullmatch(r"(?:0|[1-9][0-9]{0,2})(?:\.(?:0|[1-9][0-9]{0,2})){2}", version):
        raise SystemExit("Expected a stable version X.Y.Z with fields from 0 to 999")
    if args.publish:
        if not args.notes or run("git", "status", "--porcelain"):
            raise SystemExit("Provide --notes and commit all changes before publishing")
        commit = run("git", "rev-parse", "HEAD").decode()
        if run("gh", "api", f"repos/{REPO}/commits/main", "--jq", ".sha").decode() != commit:
            raise SystemExit("Push this commit to main first")
        tags = run("gh", "release", "list", "--repo", REPO, "--exclude-drafts", "--exclude-pre-releases",
                   "--limit", "1", "--json", "tagName", "--jq", ".[].tagName").decode()
        if tags and tuple(map(int, tags.removeprefix("v").split("."))) >= tuple(map(int, version.split("."))):
            raise SystemExit("Increase PAINTER_VERSION before publishing")
    subprocess.run(["pio", "run", "-e", "photopainter"], cwd=ROOT, check=True)
    assets = package(ROOT/".pio/build/photopainter/firmware.bin", version, args.key,
                     ROOT/"assets/update-public.pem", OUT)
    if args.publish:
        if run("git", "status", "--porcelain") or run("git", "rev-parse", "HEAD").decode() != commit:
            raise SystemExit("Source changed during build")
        subprocess.run(["gh", "release", "create", f"v{version}", *assets, "--repo", REPO,
                        "--target", commit, "--title", f"PhotoPainter v{version}", "--notes", args.notes,
                        "--latest"], cwd=ROOT, check=True)


if __name__ == "__main__":
    main()
