#!/usr/bin/env python3
"""Fill in missing PhotoPainter descriptions or smart crops, preserving user edits."""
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
    def needs_work(row):
        if args.crop_only:
            return not row.get("crop", {}).get("ai")
        return not row["title"] and not row["tags"]

    action = "crop" if args.crop_only else "describe"
    missing = [row["id"] for row in catalog() if needs_work(row)]
    print(f"{len(missing)} photos pending ({action}).", flush=True)
    if not args.apply:
        print("Use --apply to send thumbnails to OpenAI (paid).")
        return
    for photo in missing:
        idle()
        request(f"/api/{action}?id={photo}", True)
        time.sleep(0.65)
        status = idle()
        if status["error"]:
            raise SystemExit(f"Photo {photo}: {status['state']}")
        if not any(row["id"] == photo and not needs_work(row) for row in catalog()):
            raise SystemExit(f"Photo {photo}: {action} not confirmed")
        print(f"Photo {photo} ready.", flush=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", nargs="?", default="photopainter.local")
    parser.add_argument("--crop-only", action="store_true", help="add AI crops, leaving all captions as-is")
    parser.add_argument("--apply", action="store_true", help="enable paid image analysis")
    args = parser.parse_args()
    base = "http://" + args.host
    run()
