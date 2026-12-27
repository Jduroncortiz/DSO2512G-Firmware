#!/usr/bin/env python3
"""dso_pc.py - minimal PC utility for the DSO2512G V10 native firmware USB CDC protocol (V10-R25 command set, PROTO=2).

REQUIRES A REAL CONNECTED DEVICE. There is no simulator, no demo mode and no fallback waveform: without a serial port that answers '#VER' with the native
identification the tool exits with an error. NOT validated against hardware (offline-verified only; see docs/V10_NATIVE_PROTOCOL.md).

  dso_pc.py list                         serial ports (no probing)
  dso_pc.py --port PORT discover         identify the device (#VER / #CAPS)
  dso_pc.py --port PORT status|set|meas [A|B]
  dso_pc.py --port PORT wav3 out.csv     export the latest snapshot (raw 8-bit samples, offset-binary codes)
  dso_pc.py --port PORT cmd "#TB,+"      one remote-configuration command (RUN STOP SINGLE TB CHSEL CHMODE RANGE POS CPL TRIG HPOS ZPAN PROBE)
  dso_pc.py --port PORT wav2 [1|2] out.csv   display rows (WAV2,1 = main view, WAV2,2 = zoom second view): row codes 0..255 of the DISPLAY record, NOT ADC samples
  dso_pc.py --port PORT freq|auto|gen|boot   read-only status queries (#FREQ? raw counter values, UNIT=UNKNOWN; #AUTO?; #GEN? status only; startup milestones from #STATUS)
  dso_pc.py --port PORT rec [N|close]    read-only saved-record browser (#REC? / #REC,N / #REC,CLOSE): metadata only, stored records are never live captures

CSV columns: index, [time_ps (only when the device reports TIMING=NOMINAL: nominal, window geometry is inferred)], A code, [B code]. Codes are the raw
sample bytes (0x80 = offset zero); no volts are computed here because the voltage scale is nominal (CAL provenance is reported in the header comment).
"""
import argparse, csv, sys, time

NATIVE_ID = "#OK,V10-NATIVE"
REMOTE = {"#RUN", "#STOP", "#SINGLE", "#TB", "#CHSEL", "#CHMODE", "#RANGE", "#POS", "#CPL", "#TRIG", "#HPOS", "#ZPAN", "#PROBE"}
BOOT_BITS = ["ENTRY", "CLOCK", "MMU", "MEM", "LCD", "FPGA_XPORT", "FPGA_LINK", "FE_READY", "ACQ_READY", "USB", "LOOP", "FAULT", "USB_FAIL", "NOR_FAIL"]
SNAP_COLS = 300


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


def parse_wav2(line):
    """Parse '#OK,<320-byte header hex>,<A rows>[,<B rows>]' (rows = 300 lo bytes then 300 hi bytes per channel). Raises ValueError on any inconsistency."""
    line = line.strip()
    if not line.startswith("#OK,"):
        raise ValueError("not a WAV2 reply: " + line[:60])
    groups = line[4:].split(",")
    if len(groups) not in (2, 3) or len(groups[0]) != 640:
        raise ValueError("unexpected WAV2 group structure")
    raws = []
    for g in groups:
        if len(g) % 2 or any(c not in "0123456789ABCDEFabcdef" for c in g):
            raise ValueError("WAV2 group is not whole hex bytes")
        raws.append(bytes.fromhex(g))
    hdr, chans = raws[0], raws[1:]
    if any(len(c) != 2 * SNAP_COLS for c in chans) or (hdr[2] == 1) != (len(chans) == 2):
        raise ValueError("WAV2 length/channel flag inconsistent")
    return hdr, [(c[:SNAP_COLS], c[SNAP_COLS:]) for c in chans]


def decode_boot(n):
    return [name for i, name in enumerate(BOOT_BITS) if n >> i & 1]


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
    ap.add_argument("op", choices=["list", "discover", "status", "set", "meas", "wav3", "wav2", "freq", "auto", "gen", "boot", "rec", "cmd"])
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
    elif a.op == "wav2":
        args = (a.arg or "").split()
        view, out = (args[0], args[1]) if len(args) == 2 else ("1", args[0] if args else None)
        if view not in ("1", "2") or not out:
            sys.exit("usage: wav2 [1|2] out.csv")
        hdr, chans = parse_wav2(d.cmd("#WAV2," + view, timeout=30.0))
        with open(out, "w", newline="") as fh:
            fh.write("# firmware=%s view=%s kind=DISPLAYROWS (0..255 row codes of the display record; NOT ADC samples, not interpolated/raw export) run=%d\n" % (ver, "ZOOM" if view == "2" else "MAIN", hdr[0]))
            w = csv.writer(fh)
            w.writerow(["col"] + [h for i in range(len(chans)) for h in ("%s_row_lo" % "AB"[i], "%s_row_hi" % "AB"[i])])
            for i in range(SNAP_COLS):
                w.writerow([i] + [v for lo, hi in chans for v in (lo[i], hi[i])])
        print("wrote %d display columns x %d channel(s) to %s" % (SNAP_COLS, len(chans), out))
    elif a.op in ("freq", "auto", "gen"):
        print(d.cmd({"freq": "#FREQ?", "auto": "#AUTO?", "gen": "#GEN?"}[a.op]))
    elif a.op == "boot":
        r = d.cmd("#STATUS"); _, kv = parse_kv(r)
        print(r); print("startup milestones reached: " + ",".join(decode_boot(int(kv.get("BOOT", "0")))) + "  (progress evidence only)")
    elif a.op == "rec":
        print(d.cmd("#REC?" if not a.arg else "#REC," + a.arg))
    elif a.op == "cmd":
        if not a.arg or a.arg.split(",")[0].upper() not in REMOTE:
            sys.exit("only remote-configuration commands are accepted: " + " ".join(sorted(REMOTE)))
        print(d.cmd(a.arg))
    return 0


if __name__ == "__main__":
    sys.exit(main())
