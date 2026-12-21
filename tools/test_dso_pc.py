#!/usr/bin/env python3
"""Format-vector test of dso_pc.parse_wav3 (fixed strings, no device, no signal)."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dso_pc import parse_wav3
ok = "#OK,WAV3,1,ENC=U8OFF128,MASK=3,CNT=2,LEN=4,RUN=1,MODE=1,REF=1,EXP=1,LIVE=1,CAP=5,SRC=SAMPLES,STATE=LIVE,AGE=0,TIMING=NOMINAL,DT_PS=40000,DATA=80818283\n"
f, raw = parse_wav3(ok)
assert raw == bytes([0x80, 0x81, 0x82, 0x83]) and f["DT_PS"] == "40000"
for bad in (ok.replace("LEN=4", "LEN=3"), ok.replace("80818283", "808182"), ok.replace("U8OFF128", "S16"), ok.replace("8081", "80G1"), "#ERR,UNAVAILABLE,NODATA\n", ok.replace(",DATA=", ",D=")):
    try:
        parse_wav3(bad); raise SystemExit("accepted bad reply: " + bad[:50])
    except ValueError:
        pass
print("dso_pc parser: ok")
