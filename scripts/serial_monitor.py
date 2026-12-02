#!/usr/bin/env python3
"""Simple serial monitor for the ESP32 USB console.

Standard library only. Works on macOS and Linux (termios).

Usage:
    .venv/bin/python scripts/serial_monitor.py /dev/tty.usbserial-0001
    .venv/bin/python scripts/serial_monitor.py /dev/ttyUSB0 --baud 115200
"""

from __future__ import annotations

import argparse
import os
import select
import sys
import termios
import tty


def configure(fd: int, baud: int) -> None:
    speed = getattr(termios, f"B{baud}", None)
    if speed is None:
        raise SystemExit(f"baud {baud} is not supported by termios")

    attrs = termios.tcgetattr(fd)
    attrs[0] = 0  # iflag
    attrs[1] = 0  # oflag
    attrs[2] = termios.CS8 | termios.CREAD | termios.CLOCAL
    attrs[3] = 0  # lflag
    attrs[4] = speed
    attrs[5] = speed
    attrs[6][termios.VMIN] = 1
    attrs[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, attrs)


def main() -> int:
    parser = argparse.ArgumentParser(description="Monitor serial do K-Line FIT")
    parser.add_argument("port", help="ex.: /dev/tty.usbserial-0001")
    parser.add_argument("--baud", type=int, default=115200)
    args = parser.parse_args()

    try:
        fd = os.open(args.port, os.O_RDONLY | os.O_NOCTTY | os.O_NONBLOCK)
    except OSError as exc:
        print(f"failed to open {args.port}: {exc}", file=sys.stderr)
        return 1

    try:
        tty.setraw(fd)
        configure(fd, args.baud)
        print(f"monitoring {args.port} @ {args.baud} (Ctrl+C to exit)")
        while True:
            ready, _, _ = select.select([fd], [], [], 1.0)
            if not ready:
                continue
            try:
                data = os.read(fd, 4096)
            except BlockingIOError:
                continue
            if not data:
                continue
            sys.stdout.write(data.decode("utf-8", errors="replace"))
            sys.stdout.flush()
    except KeyboardInterrupt:
        print("\nexiting")
        return 0
    finally:
        os.close(fd)


if __name__ == "__main__":
    raise SystemExit(main())
