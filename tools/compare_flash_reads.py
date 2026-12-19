#!/usr/bin/env python3
"""Session-1 (non-destructive) helper: compare two or more full-chip reads of the instrument's flash. OFFLINE; only reads files you give it.
  compare_flash_reads.py READ1.bin READ2.bin [READ3.bin ...] [--reference HISTORICAL_DONOR.bin] --report REPORT.json
Prints SHA-256 of every read, whether all reads are identical, the baseline validation (boot0 / app header / body / layout / lock-block flag), and - with --reference -
per-region differences against the historical donor (immutable regions must be identical; stable regions are reported; mutable/unit regions may differ).
The report JSON is what tools/build_flash_image.py needs to call a backup 'verified' (>=2 identical reads whose SHA-256 equals the backup)."""
import argparse, json, os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from flash_baseline import *

ap = argparse.ArgumentParser(); ap.add_argument("reads", nargs="+"); ap.add_argument("--reference"); ap.add_argument("--report", required=True); a = ap.parse_args()
if os.path.exists(a.report):
    sys.exit("REFUSED: report file exists, will not overwrite: " + a.report)
paths = a.reads + ([a.reference] if a.reference else [])
for i in range(len(paths)):
    for j in range(i + 1, len(paths)):
        if os.path.exists(paths[i]) and os.path.exists(paths[j]) and (os.path.samefile(paths[i], paths[j]) or os.path.realpath(paths[i]) == os.path.realpath(paths[j])):
            sys.exit("REFUSED: inputs %d and %d are the same physical file (%s); independent reads are required" % (i + 1, j + 1, paths[i]))
if a.reference:
    rs = sha(open(a.reference, "rb").read())
    if rs != BASELINE["historical_donor_sha256"]:
        sys.exit("REFUSED: --reference SHA-256 %s is not the pinned historical donor %s" % (rs, BASELINE["historical_donor_sha256"]))
data = [open(p, "rb").read() for p in a.reads]; hs = [sha(d) for d in data]; ok = True
for p, d, h in zip(a.reads, data, hs):
    print("%s  %d bytes  sha256 %s" % (os.path.basename(p), len(d), h))
identical = len(set(hs)) == 1 and len(hs) >= 2
if len(set(hs)) > 1:
    ok = False; print("READS DIFFER (wiring/supply/reset instability, or the instrument changed state between reads):")
    for i in range(1, len(data)):
        if hs[i] != hs[0] and len(data[i]) == len(data[0]):
            r = exact_ranges(data[0], data[i]); print("  read 1 vs read %d: %d ranges, %d bytes; first at %s" % (i + 1, len(r), sum(y - x for x, y in r), hex(r[0][0]) if r else "-"))
print("reads identical: %s (count %d; at least 2 required for 'verified')" % (identical, len(data)))
facts, base_err = None, None
try:
    facts = validate_instrument_image(data[0], "read 1"); print("baseline validation: OK (boot0, app header, pinned V2.0.5-III body, erased layout, lock flag)")
except Refused as e:
    base_err = str(e); ok = False; print("baseline validation: FAILED -", e)
regs = None
if a.reference:
    ref = open(a.reference, "rb").read()
    if len(ref) != FLASH_LEN or len(data[0]) != FLASH_LEN:
        print("reference/read length is not 4 MiB: region comparison skipped"); ok = False
    else:
        regs = region_report(data[0], ref)
        for r in regs:
            flag = "" if r["differing_bytes"] == 0 else ("  <-- UNEXPECTED" if r["cls"] == "immutable" else ("  (differs; stable region: investigate)" if r["cls"] == "stable" else "  (differs; expected for this class)"))
            print("  %-22s %-9s %-34s %7d%s" % ("%s-%s" % tuple(r["range"]), r["cls"], r["what"], r["differing_bytes"], flag))
        if any(r["cls"] == "immutable" and r["differing_bytes"] for r in regs):
            ok = False
json.dump(dict(format="dso2512g-reads-report/2", ready=bool(ok and identical), read_files=[os.path.basename(p) for p in a.reads], read_sha256=hs, count=len(data), all_identical=identical,
               baseline_ok=base_err is None, baseline_error=base_err, backup_sha256=hs[0] if (ok and identical) else None, regions_vs_reference=regs,
               note="No hardware was accessed by this tool. 'verified' needs count>=2 and all_identical."), open(a.report, "x"), indent=1)
print("RESULT:", "READY (verified backup)" if (ok and identical) else "NOT READY (this report is NOT accepted as verified)"); sys.exit(0 if (ok and identical) else 1)
