#!/usr/bin/env python3
"""Decode ISO 9141-2 / OBD-II hex dumps from the firmware log.

The firmware prints lines such as:

    [KLINE] TX -> [6 bytes]: 68 6A F1 01 0C D0
    [KLINE] RX <- [8 bytes]: 48 6B 10 41 0C 1A F8 22

This script finds hex byte sequences in a text file or stdin, validates the
ISO 9141-2 checksum and prints a human-readable summary.

Usage:
    .venv/bin/python scripts/decode_kline_log.py serial.log
    pio device monitor | .venv/bin/python scripts/decode_kline_log.py -
"""

from __future__ import annotations

import argparse
import re
import sys
from typing import Iterable

HEX_SEQUENCE = re.compile(r"\b(?:[0-9A-Fa-f]{2}[ :,-]+){4,}[0-9A-Fa-f]{2}\b")

SERVICES = {
    0x01: "current data",
    0x02: "freeze frame",
    0x03: "stored DTCs",
    0x04: "clear DTCs",
    0x05: "O2 sensor results",
    0x06: "monitor results",
    0x07: "pending DTCs",
    0x08: "component control",
    0x09: "vehicle information",
    0x0A: "permanent DTCs",
}

PIDS = {
    0x01: "MIL / readiness status",
    0x04: "engine load",
    0x05: "coolant temperature",
    0x06: "STFT",
    0x07: "LTFT",
    0x0B: "MAP",
    0x0C: "RPM",
    0x0D: "vehicle speed",
    0x0E: "ignition timing advance",
    0x0F: "intake air temperature",
    0x10: "MAF",
    0x11: "TPS",
    0x1F: "engine runtime",
    0x21: "distance with MIL",
    0x2F: "fuel level",
    0x33: "barometric pressure",
    0x42: "module voltage",
    0x46: "ambient temperature",
}


def bytes_from_line(line: str) -> list[int]:
    match = HEX_SEQUENCE.search(line)
    if not match:
        return []
    raw = re.findall(r"[0-9A-Fa-f]{2}", match.group(0))
    return [int(value, 16) for value in raw]


def checksum_ok(frame: list[int]) -> bool:
    return (sum(frame[:-1]) & 0xFF) == frame[-1]


def decode_dtc(hi: int, lo: int) -> str | None:
    if hi == 0 and lo == 0:
        return None
    systems = "PCBU"
    system = systems[(hi >> 6) & 0x03]
    first = (hi >> 4) & 0x03
    rest = ((hi & 0x0F) << 8) | lo
    return f"{system}{first}{rest:03X}"


def decode_pid(pid: int, data: list[int]) -> str | None:
    if pid == 0x0C and len(data) >= 2:
        return f"RPM = {(data[0] * 256 + data[1]) / 4:.0f}"
    if pid == 0x0D and len(data) >= 1:
        return f"speed = {data[0]} km/h"
    if pid == 0x05 and len(data) >= 1:
        return f"coolant = {data[0] - 40} C"
    if pid == 0x0F and len(data) >= 1:
        return f"IAT = {data[0] - 40} C"
    if pid == 0x11 and len(data) >= 1:
        return f"TPS = {data[0] * 100 / 255:.1f} %"
    if pid == 0x0B and len(data) >= 1:
        return f"MAP = {data[0]} kPa"
    if pid == 0x42 and len(data) >= 2:
        return f"voltage = {(data[0] * 256 + data[1]) / 1000:.2f} V"
    if pid == 0x0C:
        return "RPM (short payload)"
    return None


def decode_frame(frame: list[int]) -> str:
    if len(frame) < 5:
        return "short frame"
    if not checksum_ok(frame):
        return "invalid checksum"

    first = frame[0]
    if first == 0x68:
        service = frame[3]
        payload = frame[4:-1]
        detail = SERVICES.get(service, "unknown service")
        pid_text = ""
        if service == 0x01 and payload:
            pid = payload[0]
            pid_text = f" PID {pid:02X} ({PIDS.get(pid, '?')})"
        return f"REQ  service {service:02X} ({detail}){pid_text}"

    if first == 0x48:
        service = frame[3]
        payload = frame[4:-1]
        if service == 0x7F and len(payload) >= 2:
            return f"NRC  service {payload[0]:02X} -> 0x{payload[1]:02X}"
        if service in (0x43, 0x47, 0x4A) and len(payload) >= 2:
            codes = []
            for index in range(0, len(payload) - 1, 2):
                code = decode_dtc(payload[index], payload[index + 1])
                if code:
                    codes.append(code)
            return f"RESP DTCs: {', '.join(codes) if codes else 'none'}"
        if service == 0x41 and payload:
            pid = payload[0]
            decoded = decode_pid(pid, payload[1:])
            return f"RESP PID {pid:02X} ({PIDS.get(pid, '?')}): {decoded or 'no decoder'}"
        return f"RESP service {service:02X} payload={payload}"

    return f"frame desconhecido (primeiro byte 0x{first:02X})"


def main() -> int:
    parser = argparse.ArgumentParser(description="Decodifica logs K-line ISO 9141-2")
    parser.add_argument("file", help="log file or '-' for stdin")
    args = parser.parse_args()

    source: Iterable[str]
    if args.file == "-":
        source = sys.stdin
    else:
        source = open(args.file, "r", encoding="utf-8", errors="replace")

    found = 0
    for line in source:
        frame = bytes_from_line(line)
        if not frame:
            continue
        found += 1
        print(f"{found:03d}: {' '.join(f'{b:02X}' for b in frame)}")
        print(f"     {decode_frame(frame)}")

    if found == 0:
        print("no hexadecimal frame found", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
