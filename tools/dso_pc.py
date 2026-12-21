#!/usr/bin/env python3
"""dso_pc.py - minimal PC utility for the DSO2512G V10 native firmware USB CDC protocol (V10-R16, PROTO=2).

REQUIRES A REAL CONNECTED DEVICE. There is no simulator, no demo mode and no fallback waveform: without a serial port that answers '#VER' with the native
identification the tool exits with an error. NOT validated against hardware (R16 is offline-verified only).

  dso_pc.py list                         serial ports (no probing)
  dso_pc.py --port PORT discover         identify the device (#VER / #CAPS)
  dso_pc.py --port PORT status|set|meas [A|B]
  dso_pc.py --port PORT wav3 out.csv     export the latest snapshot (raw 8-bit samples, offset-binary codes)
  dso_pc.py --port PORT cmd "#TB,+"      one remote-configuration command (RUN STOP SINGLE TB CHSEL CHMODE RANGE POS CPL TRIG HPOS)

CSV columns: index, [time_ps (only when the device reports TIMING=NOMINAL: nominal, window geometry is inferred)], A code, [B code]. Codes are the raw
sample bytes (0x80 = offset zero); no volts are computed here because the voltage scale is nominal (CAL provenance is reported in the header comment).
"""
import argparse, csv, sys, time

NATIVE_ID = "#OK,V10-NATIVE"
REMOTE = {"#RUN", "#STOP", "#SINGLE", "#TB", "#CHSEL", "#CHMODE", "#RANGE", "#POS", "#CPL", "#TRIG", "#HPOS"}


def parse_wav3(line):
    """Parse '#OK,WAV3,1,<k=v>...,DATA=<hex>' -> (fields dict, bytes). Raises ValueError on any inconsistency (never returns partial data)."""
    line = line.strip()
    if not line.startswith("#OK,WAV3,1,"):
        raise ValueError("not a WAV3 reply: " + line[:60])
    head, sep, data = line.partition(",DATA=")
    if not sep:
        raise ValueError("no DATA field")
    f = {}
    for kv in head.split(",")[3:]:
        k, _, v = kv.partition("=")
        f[k] = v
    if len(data) % 2 or any(c not in "0123456789ABCDEFabcdef" for c in data):
        raise ValueError("DATA is not whole hex bytes")
    raw = bytes.fromhex(data)
    cnt, ln = int(f["CNT"]), int(f["LEN"])
    mask = int(f["MASK"], 16)
    if f.get("ENC") != "U8OFF128":
        raise ValueError("unknown encoding " + str(f.get("ENC")))
    if ln != len(raw) or ln != cnt * (2 if mask & 2 else 1) or not (mask & 1):
        raise ValueError("length/mask inconsistent with data (%d/%d/%d, mask %d)" % (ln, cnt, len(raw), mask))
    return f, raw


def parse_kv(line):
    parts = line.strip().split(",")
    return parts, {k: v for k, _, v in (p.partition("=") for p in parts if "=" in p)}


class Dev:
    def __init__(self, port, baud=115200, timeout=3.0):
        try:
            import serial
        except ImportError:
            sys.exit("pyserial is required (pip install pyserial); there is no simulated device")
        self.s = serial.Serial(port, baud, timeout=timeout)

    def cmd(self, text, timeout=5.0):
        self.s.reset_input_buffer()
        self.s.write((text + "\n").encode("ascii"))
        end = time.time() + timeout
        buf = b""
        while time.time() < end:
            c = self.s.read(1)
            if not c:
                continue
            buf += c
            if c == b"\n":
                return buf.decode("ascii", "replace").strip()
        raise TimeoutError("no complete reply to " + text)

    def identify(self):
        r = self.cmd("#VER")
        if not r.startswith(NATIVE_ID):
            raise RuntimeError("device did not identify as the V10 native firmware: " + r)
        return r


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port")
    ap.add_argument("op", choices=["list", "discover", "status", "set", "meas", "wav3", "cmd"])
    ap.add_argument("arg", nargs="?")
    a = ap.parse_args(argv)
    if a.op == "list":
        try:
            from serial.tools import list_ports
        except ImportError:
            sys.exit("pyserial is required")
        for p in list_ports.comports():
            print(p.device, p.description, "VID:PID=%s" % ("%04X:%04X" % (p.vid, p.pid) if p.vid else "-"))
        return 0
    if not a.port:
        sys.exit("--port is required: a real device is needed")
    d = Dev(a.port)
    ver = d.identify()
    if a.op == "discover":
        print(ver)
        print(d.cmd("#CAPS"))
    elif a.op == "status":
        print(d.cmd("#STATUS"))
    elif a.op == "set":
        print(d.cmd("#SET?"))
    elif a.op == "meas":
        r = d.cmd("#MEAS" + ("," + a.arg if a.arg else ""))
        print(r)
    elif a.op == "wav3":
        if not a.arg:
            sys.exit("output CSV path required")
        f, raw = parse_wav3(d.cmd("#WAV3,1", timeout=30.0))
        n, mask = int(f["CNT"]), int(f["MASK"], 16)
        dt = int(f["DT_PS"]) if f.get("TIMING") == "NOMINAL" and f.get("DT_PS", "NA").isdigit() else None
        with open(a.arg, "w", newline="") as fh:
            fh.write("# firmware=%s capture=%s ref=%s state=%s src=%s timing=%s cal=%s tb_ns=%s vdiv_a_uv=%s vdiv_b_uv=%s trig=%s\n" % (
                ver, f.get("CAP"), f.get("REF"), f.get("STATE"), f.get("SRC"), f.get("TIMING"), f.get("CAL"), f.get("TB_NS"), f.get("VDIV_A_UV"), f.get("VDIV_B_UV"), f.get("TRIG")))
            w = csv.writer(fh)
            w.writerow(["index"] + (["time_ps"] if dt else []) + ["A_code"] + (["B_code"] if mask & 2 else []))
            for i in range(n):
                w.writerow([i] + ([i * dt] if dt else []) + [raw[i]] + ([raw[n + i]] if mask & 2 else []))
        print("wrote %d samples/channel to %s (state=%s)" % (n, a.arg, f.get("STATE")))
    elif a.op == "cmd":
        if not a.arg or a.arg.split(",")[0].upper() not in REMOTE:
            sys.exit("only remote-configuration commands are accepted: " + " ".join(sorted(REMOTE)))
        print(d.cmd(a.arg))
    return 0


if __name__ == "__main__":
    sys.exit(main())
