#!/usr/bin/env python3
"""Fill in missing PhotoPainter descriptions, without overwriting user edits."""
import argparse
import json
import time
from urllib.request import Request, urlopen


def request(path, post=False):
    req = Request(base + path, data=b"" if post else None, headers={"X-Painter": "1"})
    with urlopen(req, timeout=15) as result:
        return result.read() if post else json.load(result)


def idle():
    deadline = time.monotonic() + 240
    while time.monotonic() < deadline:
        status = request("/api/status")
        if not status["busy"] and status["timeReady"]:
            return status
        time.sleep(2)
    raise SystemExit("Frame busy or network time unavailable")


def catalog():
    before = 0
    while True:
        page = request(f"/api/catalog?id={before}")
        yield from page
        if len(page) < 12:
            return
        before = page[-1]["id"]


def run():
    idle()
    missing = [row["id"] for row in catalog() if not row["title"] and not row["tags"]]
    print(f"{len(missing)} photos without descriptions.", flush=True)
    if not args.apply:
        print("Use --apply to send thumbnails to OpenAI (paid).")
        return
    for photo in missing:
        idle()
        request(f"/api/describe?id={photo}", True)
        time.sleep(0.65)
        status = idle()
        if status["error"]:
            raise SystemExit(f"Photo {photo}: {status['state']}")
        if not any(row["id"] == photo and (row["title"] or row["tags"]) for row in catalog()):
            raise SystemExit(f"Photo {photo}: description not confirmed")
        print(f"Photo {photo} ready.", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", nargs="?", default="photopainter.local")
    parser.add_argument("--apply", action="store_true", help="enable paid image analysis")
    args = parser.parse_args()
    base = "http://" + args.host
    run()
