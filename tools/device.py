#!/usr/bin/env python3
"""Talk to Birdy Display over its USB-C port (the firmware's developer console).

    tools/.venv/bin/python tools/device.py log [--seconds 10] [--reset]
    tools/.venv/bin/python tools/device.py screenshot shot.png
    tools/.venv/bin/python tools/device.py run "rotate 90"
    tools/.venv/bin/python tools/device.py accel
    tools/.venv/bin/python tools/device.py wifi      # join another Wi-Fi; asks for the password unshown

The port is found by Espressif's USB ID; pass --port to choose. Close idf.py monitor first: only
one program can hold the port.
"""
import argparse
import base64
import getpass
import re
import sys
import time

import serial
from serial.tools import list_ports
from PIL import Image

ESPRESSIF_VID = 0x303A


def find_port():
    ports = [p.device for p in list_ports.comports() if p.vid == ESPRESSIF_VID]
    if not ports:
        sys.exit("No Birdy Display found on USB. Is it plugged in? (Hold BOOT while plugging in for download mode.)")
    return ports[0]


def open_port(port):
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = 115200
    ser.timeout = 0.2
    # On USB-Serial/JTAG, RTS high with DTR low resets the chip. The OS raises both on open, so
    # open with both high and lower RTS before DTR: the port opens without a restart.
    ser.dtr = True
    ser.rts = True
    ser.open()
    ser.rts = False
    ser.dtr = False
    return ser


def reset(ser):
    ser.dtr = False
    ser.rts = True
    time.sleep(0.2)
    ser.rts = False


def read_for(ser, seconds, until=None, after=b""):
    """Read for up to `seconds`, stopping early once `until` appears after `after`."""
    out = bytearray()
    end = time.time() + seconds
    while time.time() < end:
        out += ser.read(4096)
        start = out.find(after)
        if until and start >= 0 and until in out[start + len(after):]:
            break
    return out.decode("utf-8", "replace")


def drain(ser, quiet=0.3, limit=3.0):
    """Throw away whatever the device had already written, until it has been quiet a moment."""
    end = time.time() + limit
    last = time.time()
    while time.time() < end and time.time() - last < quiet:
        if ser.read(4096):
            last = time.time()


def run(ser, command, seconds=3.0, until=b"birdy>"):
    """Run a console command and return what it printed (from its echo to the next prompt)."""
    drain(ser)
    ser.write(command.encode() + b"\n")
    text = read_for(ser, seconds, until, after=command.encode() + b"\r\n")
    i = text.find(command + "\r\n")
    return text[i + len(command) + 2:] if i >= 0 else text


def screenshot(ser, path, tries=3):
    # Now and then the USB port drops a few bytes of a long transfer; asking again fixes it.
    for attempt in range(1, tries + 1):
        text = run(ser, "screenshot", seconds=30, until=b"-----END SCREENSHOT-----")
        m = re.search(r"-----BEGIN SCREENSHOT (\d+)x(\d+) RGB565LE-----\s*(.*?)-----END SCREENSHOT-----", text, re.S)
        if not m:
            sys.exit("No screenshot in the reply:\n" + text[-2000:])
        w, h = int(m.group(1)), int(m.group(2))
        b64 = "".join(m.group(3).split())
        raw = base64.b64decode(b64[: len(b64) // 4 * 4])
        if len(raw) == w * h * 2:
            break
        print(f"Screenshot was {len(raw)} bytes, expected {w * h * 2}; trying again", file=sys.stderr)
    else:
        sys.exit(f"No whole screenshot in {tries} tries")
    img = Image.new("RGB", (w, h))
    px = []
    for i in range(0, len(raw), 2):
        v = raw[i] | raw[i + 1] << 8
        r, g, b = v >> 11, (v >> 5) & 0x3F, v & 0x1F
        px.append((r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2))
    img.putdata(px)
    img.save(path)
    print(f"{path}: {w}x{h}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port")
    sub = ap.add_subparsers(dest="cmd", required=True)
    lg = sub.add_parser("log", help="print the log")
    lg.add_argument("--seconds", type=float, default=10)
    lg.add_argument("--reset", action="store_true", help="restart the device first")
    sc = sub.add_parser("screenshot", help="save the screen as a PNG")
    sc.add_argument("path")
    rn = sub.add_parser("run", help="run a console command")
    rn.add_argument("command")
    sub.add_parser("accel", help="the accelerometer and the rotation it asks for")
    sub.add_parser("wifi", help="join another Wi-Fi, without the card (asks for the password unshown)")
    args = ap.parse_args()

    if args.cmd == "wifi":
        print("Take the settings card out of the display first, if it's in: at power-on the card wins.")
        name = input("The Wi-Fi's name: ")
        password = getpass.getpass("Its password (not shown; press Return if it has none): ")

    ser = open_port(args.port or find_port())
    if args.cmd == "log":
        if args.reset:
            reset(ser)
        print(read_for(ser, args.seconds), end="")
    elif args.cmd == "screenshot":
        screenshot(ser, args.path)
    elif args.cmd == "run":
        print(run(ser, args.command).replace("birdy>", "").strip())
    elif args.cmd == "accel":
        print(run(ser, "accel").replace("birdy>", "").strip())
    elif args.cmd == "wifi":
        def quote(v):
            return '"' + v.replace("\\", "\\\\").replace('"', '\\"') + '"'
        text = run(ser, f"wifi {quote(name)} {quote(password)}", seconds=5, until=b"Restarting")
        # Only the display's answer: the echo of the command holds the password
        reply = [line for line in text.splitlines() if line.startswith(("Saved", "Not saved", "usage"))]
        print(reply[0] if reply else "No answer from the display. Is another program using its port?")


if __name__ == "__main__":
    main()
