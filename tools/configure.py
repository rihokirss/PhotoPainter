# /// script
# requires-python = ">=3.10"
# dependencies = ["pyserial>=3.5"]
# ///
"""Provision an attached PhotoPainter over USB. Run with uv run tools/configure.py."""
import argparse
import getpass
import json
import time

import serial

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--port", default="/dev/ttyACM0")
args = parser.parse_args()
ssid = input("Wi-Fi SSID: ")
password = getpass.getpass("Wi-Fi password: ")
token = getpass.getpass("OpenAI API key: ").strip()
if not 1 <= len(ssid.encode()) <= 32 or not 8 <= len(password.encode()) <= 63:
    raise SystemExit("Check Wi-Fi network name and password length.")
if not token.startswith("sk-") or len(token) > 300 or not token.isprintable():
    raise SystemExit("Invalid API key format.")

settings = json.dumps(dict(ssid=ssid, password=password, token=token), ensure_ascii=False)
with serial.Serial(port=None, baudrate=115200, timeout=0.5) as port:
    port.port = args.port
    port.dtr = True
    port.rts = False
    port.open()
    time.sleep(0.5)
    port.reset_input_buffer()
    port.write(("setup " + settings + "\n").encode())
    deadline = time.monotonic() + 8
    while time.monotonic() < deadline:
        if port.readline().strip() == b"Configured":
            print("Settings saved. PhotoPainter is restarting.")
            break
    else:
        raise SystemExit("No confirmation. Check the port and wait until the frame is idle.")
