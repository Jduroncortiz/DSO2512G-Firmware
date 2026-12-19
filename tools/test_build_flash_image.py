#!/usr/bin/env python3
"""Focused tests for tools/build_flash_image.py, flash_baseline.py and compare_flash_reads.py (R8.1). Offline; no hardware.
usage: test_build_flash_image.py REFERENCE_LIKE_IMAGE.bin APP_IMAGE.bin PATCH_MANIFEST.json PAYLOAD_DIR
The first argument stands in for a historical donor; the 'current backup' used below is derived from it with DIFFERENT mutable regions (sysParm, calibration, unit bytes, tables)."""
import sys, os, subprocess, tempfile, json, hashlib
ref_p, app_p, man_p, pay = sys.argv[1:5]; here = os.path.dirname(os.path.abspath(__file__)); ok = True
import shutil
_t = tempfile.mkdtemp(); shutil.copytree(here, os.path.join(_t, "tools"), ignore=shutil.ignore_patterns("__pycache__")); shutil.copytree(os.path.join(here, "..", "patcher"), os.path.join(_t, "patcher"), ignore=shutil.ignore_patterns("out_*", "__pycache__"))
C_REAL = os.path.join(here, "compare_flash_reads.py")                                   # unmodified tool: the pinned donor hash is enforced
_bj = os.path.join(_t, "patcher", "supported_flash_baseline.json"); _b = json.load(open(_bj)); _b["historical_donor_sha256"] = hashlib.sha256(open(ref_p, "rb").read()).hexdigest(); json.dump(_b, open(_bj, "w"))   # test copy pins the stand-in reference
B = os.path.join(_t, "tools", "build_flash_image.py"); C = os.path.join(_t, "tools", "compare_flash_reads.py")
sha = lambda b: hashlib.sha256(bytes(b)).hexdigest()
def py(script, *args):
    r = subprocess.run([sys.executable, "-I", script, *args], capture_output=True, text=True); return r.returncode, r.stdout + r.stderr
def chk(n, c, x=""):
    global ok; ok &= bool(c); print(("PASS " if c else "FAIL ") + n, x)
tmp = tempfile.mkdtemp()
def wr(name, b):
    p = os.path.join(tmp, name); open(p, "wb").write(bytes(b)); return p
REF = open(ref_p, "rb").read(); APP = open(app_p, "rb").read()
cur = bytearray(REF)                                   # a "current backup": same immutable firmware, different mutable/unit content
for i in range(0x2B0000, 0x2B0080): cur[i] = (i * 7) & 0xFF
for i in range(0x2B1000, 0x2B1040): cur[i] = (i * 5) & 0xFF
for i in range(0x2F3000, 0x2F3800): cur[i] = (i * 3) & 0xFF
cur[0xF000:0xF008] = bytes([0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88])
cur_p = wr("current.bin", cur); cur2_p = wr("current2.bin", cur)
def build(backup=cur_p, app=app_p, man=man_p, extra=(), out=None):
    out = out or tempfile.mkdtemp(); rc, o = py(B, "--backup", backup, "--app-image", app, "--manifest", man, "--payload-dir", pay, "--out-dir", out, *extra); return rc, o, out
# --- compare tool
rep = os.path.join(tmp, "reads.json"); rc, o = py(C, cur_p, cur2_p, "--reference", ref_p, "--report", rep)
chk("two identical reads of a current backup -> READY, mutable regions may differ from the historical donor", rc == 0 and "READY" in o and "UNEXPECTED" not in o, "")
chk("overwrite of an existing report refused", py(C, cur_p, cur2_p, "--report", rep)[0] != 0)
bad = bytearray(cur); bad[0x100000] ^= 1; rc, o = py(C, cur_p, wr("bad.bin", bad), "--report", os.path.join(tmp, "r2.json")); chk("differing reads -> NOT READY with ranges listed", rc != 0 and "READS DIFFER" in o)
rc, o = py(C, cur_p, "--report", os.path.join(tmp, "r3.json")); chk("a single read is not 'verified'", rc != 0)
imm = bytearray(cur); imm[0x31000] ^= 1; rc, o = py(C, wr("i1.bin", imm), wr("i2.bin", imm), "--reference", ref_p, "--report", os.path.join(tmp, "r4.json")); chk("immutable-region difference flagged / unknown body refused", rc != 0 and ("UNEXPECTED" in o or "FAILED" in o))
rc, o = py(C_REAL, cur_p, cur2_p, "--reference", ref_p, "--report", os.path.join(tmp, "rp.json")); chk("reference that is not the pinned historical donor is rejected", rc != 0 and "pinned historical donor" in o)
rc, o = py(C, cur_p, cur_p, "--report", os.path.join(tmp, "rs.json")); chk("the same path given twice is rejected (reads must be independent)", rc != 0 and "same physical file" in o)
lk = os.path.join(tmp, "link.bin"); os.symlink(cur_p, lk); rc, o = py(C, cur_p, lk, "--report", os.path.join(tmp, "rs2.json")); chk("a symlink to the same file is rejected", rc != 0 and "same physical file" in o)
rc, o = py(C, cur_p, cur2_p, "--reference", cur_p, "--report", os.path.join(tmp, "rs3.json")); chk("a read given as the reference is rejected", rc != 0)
nr = os.path.join(tmp, "notready.json"); rc, o = py(C, cur_p, wr("bad2.bin", bad), "--report", nr); jr = json.load(open(nr)); chk("NOT READY comparison writes ready=false and no backup hash", rc != 0 and jr["ready"] is False and jr["backup_sha256"] is None)
rc, o, _ = build(extra=["--reads-report", nr]); chk("builder refuses a NOT READY report", rc == 2 and "READY" in o)
r1 = json.load(open(rep)); r1["ready"] = False; rc, o, _ = build(extra=["--reads-report", wr("rf.json", json.dumps(r1).encode())]); chk("builder refuses a report whose ready flag is false even if everything else looks fine", rc == 2)
r1 = json.load(open(rep)); r1.pop("ready"); rc, o, _ = build(extra=["--reads-report", wr("rn.json", json.dumps(r1).encode())]); chk("builder refuses a report without the ready flag", rc == 2)
r1 = json.load(open(rep)); r1["format"] = "dso2512g-reads-report/1"; rc, o, _ = build(extra=["--reads-report", wr("rv.json", json.dumps(r1).encode())]); chk("builder refuses the old report format", rc == 2)
rr0 = json.load(open(rep)); chk("READY report carries ready=true", rr0["ready"] is True)
# --- builder, positive
rc, o, out = build(extra=["--reads-report", rep, "--name", "my_run"]); chk("verified backup builds", rc == 0, o.strip()[:100])
names = os.listdir(out); binf = [n for n in names if n.endswith(".bin")][0]; img = open(os.path.join(out, binf), "rb").read(); mm = json.load(open(os.path.join(out, binf[:-4] + ".manifest.json")))
chk("custom name keeps the enforced status suffix", binf == "my_run_CANDIDATE_NOT_PHYSICALLY_VALIDATED.bin")
chk("4 MiB; everything outside the application range equals the CURRENT backup (mutable regions, lock bytes, calibration preserved)", len(img) == 0x400000 and img[:0x30000] == bytes(cur[:0x30000]) and img[0x30000 + len(APP):] == bytes(cur[0x30000 + len(APP):]) and img[0xF000:0xF008] == cur[0xF000:0xF008] and img[0x2B1000:0x2B1040] == cur[0x2B1000:0x2B1040])
chk("manifest names the exact candidate SHA-256 and the exact backup SHA-256", mm["application_candidate"]["sha256"] == sha(APP) and mm["backup"]["sha256"] == sha(cur) and mm["backup"]["verified_by_reads_report"])
chk("changed bytes (exact, full image) differ from affected erase sectors (4 KiB granularity)", mm["changed_bytes"] < mm["affected_erase_sectors_4k"]["count"] * 4096 and mm["changed_range_count"] > mm["affected_erase_sectors_4k"]["count"])
chk("changed ranges recomputed independently equal the manifest", sum(1 for _ in mm["changed_ranges"]) == mm["changed_range_count"] and sum(1 for i in range(0x400000) if img[i] != cur[i]) == mm["changed_bytes"])
rr = json.load(open(os.path.join(out, binf[:-4] + ".recovery_reference.json"))); chk("recovery reference identifies the actual pre-programming backup", rr["backup_sha256"] == sha(cur) and len(rr["backup_sector_sha256"]) == mm["affected_erase_sectors_4k"]["count"])
chk("physical programming never authorized", mm["physical_programming_authorized"] is False)
rc, o, _ = build(extra=["--reads-report", rep, "--name", "my_run"], out=out); chk("existing outputs are never overwritten", rc == 2 and "will not overwrite" in o)
st = open(os.path.join(out, binf[:-4] + ".programming_steps.txt")).read()
secs = [int(x, 16) for x in mm["affected_erase_sectors_4k"]["addresses"]]; order = [int(w, 16) for l in st.splitlines() if l.startswith("step ") and not l.startswith("step R") for w in l.split("sectors")[1].split()]
chk("programming steps cover exactly the affected sectors, once each", sorted(order) == sorted(secs) and len(order) == len(set(order)))
chk("order: extension data first, header+scatter sector before heap sector before hook sectors", order[:3] == sorted(s for s in secs if s >= 0xCE000) and order[3] == 0x30000 and order[4] == 0x35000 and order[5:] == sorted(order[5:]), str([hex(x) for x in order]))
chk("steps file forbids powering intermediate states and keeps RESET asserted", "DO NOT power up any intermediate state" in st and "Keep RESET asserted" in st)
chk("rehearsal step R lists only extension-data sectors", "step R (rehearsal): sectors 0xce000 0xcf000 0xd0000" in st)
# --- builder, development / refusals
rc, o, out2 = build(extra=["--development", "--name", "x_NOT_AUTHORIZED"]); n2 = [n for n in os.listdir(out2) if n.endswith(".bin")][0]; chk("--development output name carries DEVELOPMENT_ONLY_NOT_AUTHORIZED_FOR_PROGRAMMING even with a custom name", rc == 0 and n2.endswith("DEVELOPMENT_ONLY_NOT_AUTHORIZED_FOR_PROGRAMMING.bin"))
rc, o, _ = build(); chk("neither reads report nor --development -> refused", rc == 2 and "reads report" in o)
rc, o, _ = build(backup=wr("other.bin", cur[:-1]), extra=["--reads-report", rep]); chk("backup not 4 MiB refused", rc == 2 and "4 MiB" in o)
rc, o, _ = build(backup=cur2_p, extra=["--reads-report", rep]); chk("reads report is for the same bytes -> accepted (identical copy)", rc == 0)
o2 = bytearray(cur); o2[0x2B0000] ^= 1; rc, o, _ = build(backup=wr("moved.bin", o2), extra=["--reads-report", rep]); chk("backup that is not the verified one (hash mismatch with report) refused", rc == 2 and "reads report SHA-256" in o)
u = bytearray(cur); u[0x40000] ^= 1; rc, o, _ = build(backup=wr("unk.bin", u), extra=["--development"]); chk("unknown application body refused", rc == 2 and "supported V2.0.5-III body" in o)
u = bytearray(cur); u[0x20] ^= 1; rc, o, _ = build(backup=wr("bt.bin", u), extra=["--development"]); chk("different boot0 (incompatible hardware revision) refused", rc == 2 and "boot0" in o)
u = bytearray(cur); u[0xF008] = 0x5D; rc, o, _ = build(backup=wr("lock.bin", u), extra=["--development"]); chk("lock block selecting the secondary slot refused", rc == 2 and "secondary slot" in o)
u = bytearray(cur); u[0xF000:0xF008] = b"\xff" * 8; rc, o, _ = build(backup=wr("blank.bin", u), extra=["--development"]); chk("blank unit lock bytes refused", rc == 2 and "blank" in o)
u = bytearray(cur); u[0xCF000] = 0; rc, o, _ = build(backup=wr("ext.bin", u), extra=["--development"]); chk("non-erased flash behind the application refused", rc == 2 and "not erased" in o)
a = bytearray(APP); a[0x20 + 0x200] ^= 1; rc, o, _ = build(app=wr("a.bin", a), extra=["--development"]); chk("candidate that is not the deterministic result refused", rc == 2 and "deterministic" in o)
a = bytearray(APP); a[0x10] ^= 1; rc, o, _ = build(app=wr("a2.bin", a), extra=["--development"]); chk("candidate with wrong size field refused", rc == 2 and "size field" in o)
a = bytearray(APP); a[8:12] = b"XXXX"; rc, o, _ = build(app=wr("a3.bin", a), extra=["--development"]); chk("candidate without .EXE marker refused", rc == 2)
m2 = json.load(open(man_p)); m2["status"] = "VALIDATED"; rc, o, _ = build(man=wr("m.json", json.dumps(m2).encode()), extra=["--development"]); chk("manifest not NOT_PHYSICALLY_VALIDATED refused", rc == 2)
print("ALL BUILDER/COMPARE TESTS PASS" if ok else "TEST FAILURES"); sys.exit(0 if ok else 1)
