#!/usr/bin/env python3
"""Capture serial output from Cardputer, optionally toggling DTR/RTS to reset."""

import argparse
import sys
import time

import serial


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--port", default="/dev/cu.usbmodem101")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--seconds", type=float, default=5.0)
    ap.add_argument("--reset", action="store_true",
                    help="toggle DTR/RTS to reset ESP32-S3 before reading")
    args = ap.parse_args()

    s = serial.Serial(args.port, args.baud, timeout=0.1)

    if args.reset:
        # ESP32 reset sequence: DTR low + RTS high → IO0 low + EN low → release EN
        s.setDTR(False)
        s.setRTS(True)
        time.sleep(0.1)
        s.setDTR(True)
        s.setRTS(False)
        time.sleep(0.1)
        s.setRTS(True)
        time.sleep(0.05)
        s.setRTS(False)

    deadline = time.time() + args.seconds
    buf = bytearray()
    while time.time() < deadline:
        chunk = s.read(4096)
        if chunk:
            buf.extend(chunk)
            sys.stdout.write(chunk.decode("utf-8", errors="replace"))
            sys.stdout.flush()
    s.close()
    print(f"\n[capture] {len(buf)} bytes total", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
