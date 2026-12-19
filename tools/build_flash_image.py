#!/usr/bin/env python3
"""Full-flash image builder for the DSO2512G (PCB V10.1.1-III, W25Q32JV, 4 MiB). R8.1. OFFLINE; touches no hardware; authorizes nothing.

    build_flash_image.py --backup CURRENT_BACKUP.bin --reads-report REPORT.json --app-image APP.bin --manifest PATCH.json --payload-dir DIR --out-dir OUT [--name BASE]
    build_flash_image.py ... --development       (backup NOT proven by a reads report: output is DEVELOPMENT ONLY)

Three artifacts, kept apart: (1) the historical immutable reference firmware (pinned by hash in patcher/supported_flash_baseline.json; the historical donor FILE is used only by
tools/verify_stock_baseline.py / compare_flash_reads.py --reference), (2) the CURRENT pre-programming backup of the actual instrument (mutable settings, records, FAT data and unit
bytes may differ from the donor), (3) the patched candidate, which is built FROM the current backup. The backup is validated against the supported immutable baseline and the
verified layout (boot0 hash + BROM checksum, app header, pinned body, erased area behind the application, lock-block boot-source flag); unknown firmware or hardware is refused.
Every byte outside [0x30000, new application end) is copied from the backup unchanged. Lock block and calibration are preserved because the output starts as a copy of the backup;
they are not excluded from the image.
'Verified' status needs a reads report (tools/compare_flash_reads.py): >=2 identical full reads whose SHA-256 equals the backup. Output names always carry the status; existing
output files are never overwritten. physical_programming_authorized is always false."""
import argparse, json, os, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from flash_baseline import *

APP_OFF, APP_HDR, SECTOR, PAGE = 0x30000, 0x20, 0x1000, 0x100
APP_LIMIT = BASELINE["application_limit"]
PROTECTED = [(0x0, 0x3000, "boot0 eGON.BT0"), (0xF000, 0x10000, "lock block page"), (0x10000, 0x11000, "stage data"), (0x170000, 0x180000, "secondary application slot"),
             (0x2B0000, 0x2B1000, "sysParm"), (0x2B1000, 0x2B2000, "calibration"), (0x2F2000, 0x2FD000, "records/tables")]
ST_VERIFIED, ST_DEV = "CANDIDATE_NOT_PHYSICALLY_VALIDATED", "DEVELOPMENT_ONLY_NOT_AUTHORIZED_FOR_PROGRAMMING"


def build(a):
    backup = open(a.backup, "rb").read(); cand = open(a.app_image, "rb").read()
    validate_instrument_image(backup, "backup")
    verified = False
    if a.reads_report:
        rr = json.load(open(a.reads_report))
        need(rr.get("format") == "dso2512g-reads-report/2" and rr.get("ready") is True and rr.get("all_identical") and rr.get("count", 0) >= 2 and rr.get("baseline_ok"), "reads report is not an overall READY result (ready=true, >=2 identical reads, valid baseline, no unexpected immutable difference)")
        need(rr.get("backup_sha256") == sha(backup), "reads report SHA-256 (%s) is not the supplied backup's (%s)" % (rr.get("backup_sha256"), sha(backup)))
        verified = True
    need(verified or a.development, "REFUSED: no reads report proving a verified backup. Pass --reads-report (from compare_flash_reads.py) or --development; development output is NOT authorized for programming.")
    dsz = struct.unpack_from("<I", backup, APP_OFF + 0x10)[0]
    h = bytes(backup[APP_OFF:APP_OFF + APP_HDR])
    csz = struct.unpack_from("<I", cand, 0x10)[0]
    need(cand[8:12] == b".EXE" and cand[0x14:0x18] == b"EXEC", "candidate: application header markers missing")
    need(csz == len(cand), "candidate: header size field %#x != file length %#x" % (csz, len(cand)))
    need(cand[:0x10] == h[:0x10] and cand[0x14:0x20] == h[0x14:0x20], "candidate: header differs from the backup's outside the size field")
    end = APP_OFF + csz
    need(csz >= dsz and end <= APP_LIMIT, "candidate application region ends at %#x (must be >= stock end and <= %#x)" % (end, APP_LIMIT))
    man = json.load(open(a.manifest))
    need(man.get("status") == "NOT_PHYSICALLY_VALIDATED", "patch manifest status must be NOT_PHYSICALLY_VALIDATED")
    need(BASELINE["app_body"]["sha256"] in man.get("accepted_base_sha256", []), "patch manifest does not accept the supported body")
    with tempfile.TemporaryDirectory() as t:                      # deterministic re-derivation from the BACKUP's own application + manifest + payload
        base = os.path.join(t, "base.bin"); open(base, "wb").write(backup[APP_OFF:APP_OFF + dsz])
        r = subprocess.run([sys.executable, "-I", os.path.join(HERE, "..", "patcher", "fwpatch.py"), "apply", "--base", base, "--manifest", a.manifest, "--payload-dir", a.payload_dir,
                            "--header-size", "0x20", "--out", os.path.join(t, "o.bin"), "--report", os.path.join(t, "r.json")], capture_output=True, text=True)
        need(r.returncode == 0, "patch manifest does not apply to the backup's application: " + (r.stdout + r.stderr).strip())
        derived = open(os.path.join(t, "o.bin"), "rb").read()
    need(derived == cand, "supplied candidate is NOT the deterministic result of backup application + manifest (sha %s vs %s)" % (sha(cand), sha(derived)))
    need(man.get("result_sha256") in (None, sha(cand[APP_HDR:])), "manifest result_sha256 differs from the candidate body")
    for lo, hi, name in PROTECTED:
        need(end <= lo or APP_OFF >= hi, "application range [%#x,%#x) overlaps protected region %s [%#x,%#x)" % (APP_OFF, end, name, lo, hi))
    out = bytearray(backup); out[APP_OFF:end] = cand
    need(len(out) == FLASH_LEN, "internal: output length")
    ch = exact_ranges(backup, bytes(out))                          # exact, over the complete 4 MiB image
    for lo, hi in ch:
        need(APP_OFF <= lo and hi <= end, "difference outside the authorized application range: [%#x,%#x)" % (lo, hi))
    need(bytes(out[:APP_OFF]) == backup[:APP_OFF] and bytes(out[end:]) == backup[end:], "bytes outside the application region changed")
    need(boot0_checksum_ok(bytes(out)) and bytes(out[APP_OFF:end]) == cand, "output re-verification failed")
    sectors = sorted({s for lo, hi in ch for s in range(lo // SECTOR, (hi - 1) // SECTOR + 1)})
    pages = sorted({p for lo, hi in ch for p in range(lo // PAGE, (hi - 1) // PAGE + 1)})
    status = ST_VERIFIED if verified else ST_DEV
    ext_first = (APP_OFF + dsz) // SECTOR                       # first sector that holds only extension data (stock body ends inside the sector before it or at its start)
    heap = [(int(e["addr"], 16) - 0x80000000 + APP_OFF + APP_HDR) // SECTOR for e in man.get("edits", []) if int(e["addr"], 16) == 0x80005350]
    grpA = [x for x in sectors if x >= (APP_OFF + dsz) // SECTOR]                       # extension data (+ tail of stock body): inert until the scatter table is switched
    grpB = [x for x in sectors if x == APP_OFF // SECTOR]                               # header size field + scatter table: the activation switch
    grpC = [x for x in sectors if x in heap and x not in grpA + grpB]                   # heap base moved above the extension before any hook can run
    grpD = [x for x in sectors if x not in grpA + grpB + grpC]                          # hook words, ascending
    steps = [("R (rehearsal)", grpA), ("1 extension data", grpA), ("2 header + scatter table", grpB), ("3 heap base", grpC)] + [("4 hook sector %#x" % (x * SECTOR), [x]) for x in grpD]
    steplines = ["# PROPOSED programming order (NOT AUTHORIZED; needs a tool that erases/writes only these sectors - see recovery/PROGRAMMER_CAPABILITY_R8_1.md).",
                 "# DO NOT power up any intermediate state (after step 2 the scatter table is active while the original heap base is still below the extension RAM). Keep RESET asserted from the first erase until the COMPLETE candidate is programmed and whole-chip verified. After EACH step: read back the written sectors and compare with the image.",
                 "# Rehearsal R = extension data only (scatter table untouched): a SEPARATE experiment, the only partial state that may be powered up. Restore = same sectors from the backup file; if a step fails keep RESET asserted and restore before powering up."]
    for label, ss in steps:
        if not ss: continue
        steplines.append("step %s: sectors %s" % (label, " ".join("%#x" % (x * SECTOR) for x in ss)))
        for x in ss: steplines.append("  layout: %08x:%08x s%x" % (x * SECTOR, x * SECTOR + SECTOR - 1, x * SECTOR))
        steplines.append("  flashrom -p ch341a_spi -c <chip> -l <that layout file> -i <region> -w <IMAGE.bin> -V      # write;  restore: -w <BACKUP.bin>")
    base_name = (a.name or "DSO2512G_V10.1.1-III_FULL_4MiB").rstrip("._ -")
    name = base_name if base_name.endswith(status) else base_name + "_" + status          # status is enforced even for custom names
    os.makedirs(a.out_dir, exist_ok=True)
    P = lambda s: os.path.join(a.out_dir, name + s)
    outs = [P(s) for s in (".bin", ".manifest.json", ".changed_ranges.txt", ".recovery_reference.json", ".verification.txt", ".programming_steps.txt")]
    for p in outs:
        need(not os.path.exists(p), "output file exists, will not overwrite: " + p)
    m = dict(format="dso2512g-full-flash-build/2", tool="tools/build_flash_image.py (R8.1)", status=status, physical_programming_authorized=False,
             note="No physical programming, erasure or destructive operation is authorized by this file. Authorization is a separate Operator decision.",
             backup=dict(sha256=sha(backup), verified_by_reads_report=verified, reads_report_sha256=sha(open(a.reads_report, "rb").read()) if verified else None),
             immutable_baseline=dict(boot0_sha256=BASELINE["boot0"]["sha256"], app_body_sha256=BASELINE["app_body"]["sha256"], historical_donor_sha256=BASELINE["historical_donor_sha256"]),
             application_candidate=dict(sha256=sha(cand), length=len(cand), range=[hex(APP_OFF), hex(end)], patch_manifest_sha256=sha(open(a.manifest, "rb").read())),
             output=dict(file=os.path.basename(outs[0]), sha256=sha(bytes(out)), length=len(out)),
             changed_bytes=sum(hi - lo for lo, hi in ch), changed_range_count=len(ch), changed_ranges=[[hex(lo), hex(hi), hi - lo] for lo, hi in ch],
             affected_erase_sectors_4k=dict(count=len(sectors), addresses=[hex(s * SECTOR) for s in sectors]),
             affected_pages_256=dict(count=len(pages)),
             note_sectors="Changed BYTES and affected ERASE SECTORS are different quantities: programming must erase a whole 4 KiB sector even when one byte differs, and rewrite every byte of it (including unchanged ones) from the image.",
             preserved="every byte outside the application range is identical to the backup (including lock block 0xF000, calibration 0x2B1000, sysParm 0x2B0000, secondary slot, tables)")
    for p, content in zip(outs, [bytes(out), json.dumps(m, indent=1).encode(),
            ("".join("%#08x-%#08x  %d bytes\n" % (lo, hi, hi - lo) for lo, hi in ch) + "changed bytes %d in %d ranges; affected 4 KiB erase sectors %d: %s; affected 256 B pages %d\n" %
             (m["changed_bytes"], len(ch), len(sectors), " ".join(hex(s * SECTOR) for s in sectors), len(pages))).encode(),
            json.dumps(dict(purpose="Recovery reference: the actual PRE-PROGRAMMING BACKUP of this instrument. Restoring = rewriting exactly the listed sectors from that file; success = whole-chip read equals the backup SHA-256 AND stock operation (HW_EVALUATION).",
                            backup_sha256=sha(backup), backup_verified_by_reads_report=verified, restore_sectors_4k=[hex(s * SECTOR) for s in sectors],
                            backup_sector_sha256={hex(s * SECTOR): sha(backup[s * SECTOR:(s + 1) * SECTOR]) for s in sectors}, output_sha256=sha(bytes(out))), indent=1).encode(),
            ("\n".join(["backup 4 MiB, boot0 hash+checksum, app header, pinned body, erased layout, lock flag: OK", "reads report: %s" % ("proves >=2 identical reads, SHA-256 matches backup" if verified else "NONE (development)"),
                        "candidate == deterministic result of backup application + manifest: OK (sha %s)" % sha(cand), "application range [%#x,%#x) inside [%#x,%#x): OK" % (APP_OFF, end, APP_OFF, APP_LIMIT),
                        "all %d changed bytes (%d ranges) inside the application range: OK" % (m["changed_bytes"], len(ch)), "%d affected 4 KiB erase sectors, %d pages" % (len(sectors), len(pages)),
                        "output sha256 %s" % sha(bytes(out)), "STATUS %s; physical_programming_authorized=false" % status]) + "\n").encode(), ("\n".join(steplines) + "\n").encode()]):
        with open(p, "xb") as f:        # exclusive create: never overwrites
            f.write(content)
    return m, name


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--backup", required=True); ap.add_argument("--reads-report"); ap.add_argument("--development", action="store_true")
    ap.add_argument("--app-image", required=True); ap.add_argument("--manifest", required=True); ap.add_argument("--payload-dir", required=True)
    ap.add_argument("--out-dir", required=True); ap.add_argument("--name")
    a = ap.parse_args()
    try:
        m, name = build(a)
    except Refused as e:
        print("REFUSED:", e, file=sys.stderr); return 2
    print("OK", name, m["output"]["sha256"], "changed bytes", m["changed_bytes"], "sectors", m["affected_erase_sectors_4k"]["count"], "status", m["status"]); return 0


if __name__ == "__main__":
    sys.exit(main())
