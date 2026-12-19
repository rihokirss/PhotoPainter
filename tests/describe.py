"""Exercise the real CLI against a local, paginated catalog. No API credentials."""
from http.server import BaseHTTPRequestHandler, HTTPServer
import json
from pathlib import Path
import subprocess
import sys
import threading
import unittest
from urllib.parse import parse_qs, urlsplit

ROOT = Path(__file__).resolve().parents[1]


class CatalogHandler(BaseHTTPRequestHandler):
    def log_message(self, *args):
        pass

    def do_GET(self):
        url = urlsplit(self.path)
        if url.path == "/api/status":
            value = {"busy": False, "timeReady": True, "error": False}
        elif url.path == "/api/catalog":
            before = int(parse_qs(url.query)["id"][0])
            value = [r for r in self.server.photos if not before or r["id"] < before][:12]
        else:
            return self.send_error(404)
        self.send_response(200)
        self.end_headers()
        self.wfile.write(json.dumps(value).encode())

    def do_POST(self):
        url = urlsplit(self.path)
        if self.headers.get("X-Painter") != "1" or url.path not in ("/api/describe", "/api/crop"):
            return self.send_error(403)
        index = int(parse_qs(url.query)["id"][0])
        self.server.calls.append(index)
        row = next(row for row in self.server.photos if row["id"] == index)
        if url.path == "/api/crop":
            row.update(crop={"ai": True})
        else:
            row.update(title="Talvine mets", tags="kuusk, lumi")
        self.send_response(202)
        self.end_headers()


class Backfill(unittest.TestCase):
    def test_only_empty_photos_across_pages(self):
        with HTTPServer(("127.0.0.1", 0), CatalogHandler) as server:
            server.photos = [
                {"id": i, "title": "Käsitsi" if i > 2 else "", "tags": "rand" if i == 2 else ""}
                for i in range(15, 0, -1)
            ]
            server.calls = []
            thread = threading.Thread(target=server.serve_forever, daemon=True)
            thread.start()
            try:
                cmd = [sys.executable, str(ROOT / "tools/describe.py"), "127.0.0.1:%d" % server.server_port]
                subprocess.run(cmd, check=True, capture_output=True, timeout=10)
                self.assertEqual(server.calls, [])
                for _ in range(2):
                    subprocess.run(cmd + ["--apply"], check=True, capture_output=True, timeout=10)
                    self.assertEqual(server.calls, [1])
                for row in server.photos:
                    row["crop"] = {"ai": row["id"] != 3}
                for _ in range(2):
                    subprocess.run(cmd + ["--crop-only", "--apply"], check=True, capture_output=True, timeout=10)
                    self.assertEqual(server.calls, [1, 3])
                self.assertEqual(server.photos[-3]["title"], "Käsitsi")
            finally:
                server.shutdown()
                thread.join()


if __name__ == "__main__":
    unittest.main()
