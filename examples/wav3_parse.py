#!/usr/bin/env python3
"""Parse one '#WAV3,1' reply line (see docs/USB_COMMAND_REFERENCE.md). Standard library only; reads a line from argv[1] or stdin.
Output: fields plus samples as signed counts (byte - 128). These are raw counts, NOT volts. Offline example: not connected to any instrument."""
import sys

def parse_wav3(line):
    line = line.strip()
    if line.startswith("#ERR"):
        raise ValueError("instrument error reply: " + line)
    head, sep, data = line.partition(",DATA=")
    if not sep or not head.startswith("#OK,WAV3,1,"):
        raise ValueError("not a WAV3 v1 frame")
    f = dict(kv.split("=", 1) for kv in head[len("#OK,WAV3,1,"):].split(","))
    cnt, ln, mask = int(f["CNT"]), int(f["LEN"]), int(f["MASK"], 16)
    nbuf = bin(mask & 3).count("1")
    if ln != cnt * nbuf or len(data) != 2 * ln:
        raise ValueError("length fields inconsistent with payload")
    raw = bytes.fromhex(data)
    bufs = [raw[i * cnt:(i + 1) * cnt] for i in range(nbuf)]
    return f, [[b - 128 for b in buf] for buf in bufs]

if __name__ == "__main__":
    frame = sys.argv[1] if len(sys.argv) > 1 else sys.stdin.readline()
    fields, bufs = parse_wav3(frame)
    print(fields)
    for i, b in enumerate(bufs):
        print("buffer", i, "counts(byte-128):", b[:16], "..." if len(b) > 16 else "")
