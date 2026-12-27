#!/usr/bin/env python3
"""V10-R25 local evaluation-candidate assembler (OFFLINE, LOCAL ONLY).
Rebuilds the native application from clean output directories (twice, to check reproducibility), builds the separately identified DIAG configuration, assembles the
application-level candidate image and writes a build manifest. Everything it writes contains or derives from stock-derived resources and is therefore LOCAL ONLY
(never distributable). It produces NO full-flash image, NO programmer script and does not touch bootloader/lock/settings/calibration regions.

  make_eval_candidate.py --stock-body BODY.bin --out EVAL_LOCAL_ONLY_dir [--toolchain-bin DIR]

Requires: GNU make, python3 (stdlib only), the reference arm-none-eabi toolchain, git (optional, for provenance), and the user's own stock body (hash-pinned by the extractors).
"""
import argparse, hashlib, json, os, shutil, subprocess, sys, time, pathlib
ROOT = pathlib.Path(__file__).resolve().parent.parent
BANNER = "NOT HARDWARE VALIDATED - NOT AUTHORIZED FOR INSTALLATION"
def sh(cmd, **kw):
    r = subprocess.run(cmd, capture_output=True, text=True, **kw)
    return r
def sha(p): return hashlib.sha256(pathlib.Path(p).read_bytes()).hexdigest()
SYNTHETIC_SENTINEL = b"DSO2512G-SYNTHETIC-LCD-PLACEHOLDER-NOT-FOR-RELEASE"   # see tools/make_stub_lcd_init.py
REFUSE_SYNTHETIC_EXIT = 3   # policy rejection (distinct from build failures, which exit 1)
def refuse_if_synthetic(path, label):
    """Policy: an image linked with the synthetic placeholder LCD table can never become an evaluation candidate. Prints the policy message and exits 3."""
    if SYNTHETIC_SENTINEL in pathlib.Path(path).read_bytes():
        print("refusing: build %s contains the SYNTHETIC placeholder LCD table (never a candidate)" % label, file=sys.stderr); sys.exit(REFUSE_SYNTHETIC_EXIT)
def build(out, body, extra=None):
    if os.environ.get("LCD_INIT_SEQ"): sys.exit("refusing: LCD_INIT_SEQ is set in the environment; candidates must use the table generated from the stock body")
    shutil.rmtree(ROOT / out, ignore_errors=True)
    cmd = ["make", "-j4", "-C", str(ROOT), "OUT=" + out, "STOCK_BODY=" + str(body)] + (["EXTRA_CFLAGS=" + extra] if extra else []) + ["all", "undef-app", "stack-check"]
    r = sh(cmd)
    if r.returncode or "no undefined symbols" not in r.stdout or "-> OK" not in r.stdout:
        sys.exit("build failed (%s):\n%s\n%s" % (out, r.stdout[-1500:], r.stderr[-1500:]))
    refuse_if_synthetic(ROOT / out / "v10_app.bin", out)
    st = [l for l in r.stdout.splitlines() if "main bound" in l][-1]
    return st
def main():
    ap = argparse.ArgumentParser(); ap.add_argument("--stock-body", required=True); ap.add_argument("--out", required=True); ap.add_argument("--toolchain-bin")
    a = ap.parse_args()
    if "LOCAL_ONLY" not in pathlib.Path(a.out).name: sys.exit("output directory name must contain LOCAL_ONLY")
    if a.toolchain_bin: os.environ["PATH"] = a.toolchain_bin + os.pathsep + os.environ["PATH"]
    body = pathlib.Path(a.stock_body).resolve()
    s1 = build("out/repro1", body); s2 = build("out/repro2", body)
    b1, b2 = ROOT / "out/repro1/v10_app.bin", ROOT / "out/repro2/v10_app.bin"
    if sha(b1) != sha(b2): sys.exit("NOT REPRODUCIBLE: two clean builds differ")
    sd = build("out/repro_diag", body, "-DV10_DIAG")
    out = pathlib.Path(a.out).resolve(); out.mkdir(parents=True, exist_ok=True)
    for n in ("v10_app.bin", "v10_app.elf", "v10_app.map"): shutil.copy(ROOT / "out/repro1" / n, out / n)
    shutil.copy(ROOT / "out/repro_diag/v10_app.bin", out / "v10_app_DIAG.bin"); shutil.copy(ROOT / "out/repro_diag/v10_app.elf", out / "v10_app_DIAG.elf")
    cd = out / "LOCAL_ONLY_candidate"; shutil.rmtree(cd, ignore_errors=True)
    r = sh([sys.executable, str(ROOT / "tools/make_app_image.py"), "build", str(out / "v10_app.bin"), str(cd), "--elf", str(out / "v10_app.elf"), "--local-stock-derived"])
    if r.returncode: sys.exit("image tool failed: " + r.stdout + r.stderr)
    cdd = out / "LOCAL_ONLY_candidate_DIAG"; shutil.rmtree(cdd, ignore_errors=True)
    r = sh([sys.executable, str(ROOT / "tools/make_app_image.py"), "build", str(out / "v10_app_DIAG.bin"), str(cdd), "--elf", str(out / "v10_app_DIAG.elf"), "--local-stock-derived"])
    if r.returncode: sys.exit("image tool failed (diag): " + r.stdout + r.stderr)
    gen = {p.name: sha(p) for p in sorted((ROOT / "stock_derived/generated").glob("*.c"))}
    git = sh(["git", "-c", "safe.directory=*", "-C", str(ROOT), "rev-parse", "HEAD"]).stdout.strip(); dirty = bool(sh(["git", "-c", "safe.directory=*", "-C", str(ROOT), "status", "--porcelain"]).stdout.strip())
    tc = sh(["arm-none-eabi-gcc", "--version"]).stdout.splitlines()[0]
    m = {"status": BANNER, "distributable": False, "contains_stock_derived_tables": True, "source_commit": git, "source_tree_dirty": dirty, "toolchain": tc,
         "build_commands": ["make OUT=<clean dir> STOCK_BODY=<stock body> all undef-app stack-check", "make OUT=<clean dir> STOCK_BODY=<stock body> EXTRA_CFLAGS=-DV10_DIAG all undef-app stack-check", "python3 tools/make_app_image.py build <app.bin> <LOCAL_ONLY dir> --elf <app.elf> --local-stock-derived"],
         "flags": "-mcpu=arm926ej-s -marm -mfloat-abi=soft -ffreestanding -Os -Wall -Wextra -Werror -fstack-usage; defaults: V10_SHUTDOWN_ENABLE off, V10_NO_MMU/V10_NO_LATCH/V10_NO_PE6_PULSE off",
         "stock_body_sha256": sha(body), "generated_resource_sha256": gen,
         "app": {"bytes": (out / "v10_app.bin").stat().st_size, "sha256": sha(out / "v10_app.bin")}, "candidate": {"bytes": (cd / "app_candidate.bin").stat().st_size, "sha256": sha(cd / "app_candidate.bin")},
         "diag_app": {"bytes": (out / "v10_app_DIAG.bin").stat().st_size, "sha256": sha(out / "v10_app_DIAG.bin")}, "diag_candidate": {"bytes": (cdd / "app_candidate.bin").stat().st_size, "sha256": sha(cdd / "app_candidate.bin")},
         "stack_static_bound": {"default": s1, "diag": sd}, "reproducible_two_clean_builds": True, "created_utc": time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime()),
         "limitations": ["not hardware validated", "no boot attempted", "application-level image only (header + body for flash 0x30000); no full-flash image", "stack bound is a static estimate, not a measurement", "PE6 meaning, watchdog timeout, BROM state unverified"]}
    (out / "BUILD_MANIFEST.json").write_text(json.dumps(m, indent=1) + "\n")
    (out / "README_LOCAL_ONLY.txt").write_text(BANNER + "\n\nThis directory contains binaries built with locally extracted stock-derived resources (LCD init sequence, generator ROM table, interpolation table B). It must never be published or redistributed.\nSee docs/V10_NATIVE_EVALUATION_PLAN.md for the staged procedure; no stage here authorizes installation.\n")
    for d in ("out/repro1", "out/repro2", "out/repro_diag"): shutil.rmtree(ROOT / d, ignore_errors=True)
    print("OK", out); print(json.dumps({k: m[k] for k in ("app", "candidate", "diag_app", "diag_candidate", "stack_static_bound", "reproducible_two_clean_builds")}, indent=1))
if __name__ == "__main__": main()
