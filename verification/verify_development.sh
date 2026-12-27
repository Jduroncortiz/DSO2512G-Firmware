#!/usr/bin/env bash
# Development verification (branch `develop`). NOT the frozen R8.1 verification (that is verify_package.sh, valid only for the R8.1 tree/tag).
# usage: verify_development.sh [--xpack XPACK_DIR] [--stock-body FILE] [--tiers 1,2,3,4] [--expect-app-sha256 HEX]
#   Tier 1  source-only compilation   (needs --xpack; uses a SYNTHETIC placeholder LCD table; images are NOT equivalent, never flash). Also: build-dependency regression
#                                     (header/flag/LCD-table changes rebuild what they must; incremental == clean) and the synthetic-build refusal checks (policy exit codes).
#   Tier 2  host regression           (host cc/ASan/UBSan; tests needing stock input or missing vectors are reported SKIPPED, never passed)
#   Tier 3  distribution verification (tracked-tree filename/hash/content policy incl. closed private-vector directory, release-checksum tool selftest, python syntax; this is NOT a licensing/provenance review)
#   Tier 4  complete local build      (needs --xpack AND --stock-body = your own V2.0.5-III body, SHA-256 pinned; PRIVATE inputs, never run in public CI)
#   Tier 5  physical qualification    (never automated: docs/V10_NATIVE_EVALUATION_PLAN.md, Operator authorisation required)
# Default tiers: 1,2,3 (+4 when --stock-body is given). No firmware is modified; outputs go to v10_firmware/out/{ci_source_only,host,local_full} and arm_build/out.
# Tier 2 'host regression' covers the host-testable parts only; tests that need private vectors or the private stock body are SKIPPED (never passed) and listed at the end.
set -u -o pipefail
XPACK=""; STOCK=""; TIERS=""; EXPECT=""
while [ $# -gt 0 ]; do case "$1" in
  --xpack) XPACK="$2"; shift 2;; --stock-body) STOCK="$2"; shift 2;; --tiers) TIERS="$2"; shift 2;; --expect-app-sha256) EXPECT="$2"; shift 2;;
  -h|--help) sed -n 2,13p "$0"; exit 0;; *) echo "unknown argument: $1" >&2; exit 2;; esac; done
HERE="$(cd "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)" || exit 2; cd "$HERE" || exit 2
[ -n "$TIERS" ] || { TIERS="1,2,3"; [ -n "$STOCK" ] && TIERS="1,2,3,4"; }
has() { case ",$TIERS," in *",$1,"*) return 0;; *) return 1;; esac; }
LOGDIR="${LOGDIR:-$HERE/verification/logs}"; mkdir -p "$LOGDIR"
PASS=0; FAIL=0; SKIP=0; SKIPPED_LIST=""
ok()   { PASS=$((PASS+1)); printf 'ok      %s\n' "$*"; }
skip() { SKIP=$((SKIP+1)); SKIPPED_LIST="$SKIPPED_LIST\n  - $*"; printf 'SKIPPED %s\n' "$*"; }
bad()  { FAIL=$((FAIL+1)); printf 'FAILED  %s\n' "$*"; }
run() { local name="$1"; shift; "$@" >"$LOGDIR/$name.log" 2>&1; local rc=$?
  [ $rc -eq 0 ] || { bad "$name (exit $rc; log $LOGDIR/$name.log)"; tail -n 8 "$LOGDIR/$name.log" | sed 's/^/        | /'; }; return $rc; }
# policy refusal: the command must exit with EXACTLY the policy status AND print the expected policy message (any other failure - crash, missing file, usage error - is a test failure)
refuses() { local name="$1" want_rc="$2" pat="$3"; shift 3; local o rc; o=$("$@" 2>&1); rc=$?
  if [ "$rc" -eq "$want_rc" ] && printf '%s' "$o" | grep -Fq -- "$pat"; then ok "$name (exit $rc, policy message present)"; return 0; fi
  bad "$name: expected exit $want_rc with message '$pat', got exit $rc: $(printf '%s' "$o" | head -n 2 | tr '\n' ' ')"; return 1; }
# success needs exit status 0 AND a marker: 'ALL ... PASS' or '<n> checks, 0 failures' (and no non-zero failure count)
passmark() { grep -Eq 'PASS$|, 0 failures' "$1" && ! grep -Eq ', [1-9][0-9]* failures' "$1"; }
# test targets, by input requirement (derived from v10_firmware/Makefile and the test sources)
PLAIN="r14meas r16 r19-life r21-app r22-app r24-rec r25-nav dsp wfdiff"
VECTOR="r9 r10 r12 r13 r13wf r14key r15key r15meas r17 r18 r19 r20-zoomauto r21-roll r22-auto"
NEEDSTOCK="hosttest hosttest-r5 hosttest-r13app hosttest-r23-app hosttest-r23-interp hosttest-r23-pwrkey hosttest-r24-norm hosttest-r24-freq"
if { has 1 || has 4; }; then
  [ -n "$XPACK" ] && [ -x "$XPACK/bin/arm-none-eabi-gcc" ] || { echo "VERIFY: FAILED: --xpack must point to xPack arm-none-eabi-gcc 14.2.1-1.1" >&2; exit 2; }
  export PATH="$XPACK/bin:$PATH"; echo "toolchain: $(arm-none-eabi-gcc --version | head -n1)"
fi
if has 1; then echo "== Tier 1: source-only compilation (synthetic placeholder LCD table; NOT equivalent, never flash)"
  run t1_arm_g3 make -C arm_build g3 XPACK_DIR="$XPACK" && ok "arm_build g3 (Track B extension, no stock input)"
  run t1_arm_min make -C arm_build minimal XPACK_DIR="$XPACK" && ok "arm_build minimal"
  rm -rf v10_firmware/out/ci_source_only; mkdir -p v10_firmware/out/ci_source_only
  python3 -I v10_firmware/tools/make_stub_lcd_init.py v10_firmware/out/ci_source_only/lcd_init_seq_stub.c || bad "stub table"
  S="LCD_INIT_SEQ=out/ci_source_only/lcd_init_seq_stub.c OUT=out/ci_source_only XPACK_DIR=$XPACK"
  run t1_build_deps_arm bash verification/test_build_deps_arm.sh "$XPACK" && { passmark "$LOGDIR/t1_build_deps_arm.log" && ok "arm_build g3 build-dependency regression (headers, flags, linker scripts; incremental == clean)" || bad "arm_build dependency regression: exit 0 but no PASS marker"; }
  run t1_build_deps_neg bash verification/test_build_deps_negative.sh "$XPACK" && { passmark "$LOGDIR/t1_build_deps_neg.log" && ok "dependency regressions fail closed when a build fails (negative regression)" || bad "negative regression: exit 0 but no PASS marker"; }
  run t1_v10_bringup make -C v10_firmware $S lcd_bringup undef && ok "v10 lcd_bringup compiles and links; no undefined symbols"
  run t1_v10_app make -C v10_firmware $S v10_app undef-app && ok "v10_app compiles and links; no undefined symbols"
  run t1_stack make -C v10_firmware $S stack-check && ok "v10_app stack bound within budget"
  # build classification, SCOPE: the artifacts of THIS directory (images linked with the synthetic LCD table) are checked below; arm_build g3/minimal contain no LCD table and are not synthetic.
  SENT=DSO2512G-SYNTHETIC-LCD-PLACEHOLDER-NOT-FOR-RELEASE; T1=v10_firmware/out/ci_source_only
  for b in v10_app lcd_bringup; do grep -aq "$SENT" "$T1/$b.bin" && ok "$b.bin carries the synthetic-build sentinel" || bad "$b.bin lacks the synthetic-build sentinel"; done
  # policy refusals (exact exit status + message): make_app_image verify/build exit 3 'refusing: image/body was linked with the SYNTHETIC placeholder'; check_dist exits 1 with a FORBIDDEN line
  refuses "make_app_image verify refuses the synthetic image" 3 "linked with the SYNTHETIC placeholder LCD table" python3 -I v10_firmware/tools/make_app_image.py verify "$T1/v10_app.bin"
  refuses "make_app_image build refuses the synthetic image" 3 "linked with the SYNTHETIC placeholder LCD table" python3 -I v10_firmware/tools/make_app_image.py build "$T1/v10_app.bin" "$T1/LOCAL_ONLY_refuse_test" --local-stock-derived
  [ ! -e "$T1/LOCAL_ONLY_refuse_test/app_candidate.bin" ] && ok "refused build wrote no candidate" || bad "refused build wrote a candidate file"
  refuses "check_dist refuses the synthetic output directory" 1 "FORBIDDEN: " python3 -I v10_firmware/tools/check_dist.py "$T1"
  refuses "check_dist reports an unusable directory as an error (exit 2), not as clean or as a refusal" 2 "check_dist ERROR" python3 -I v10_firmware/tools/check_dist.py "$T1/does_not_exist"
  refuses "make_eval_candidate guard refuses the synthetic image (exit 3)" 3 "SYNTHETIC placeholder LCD table" python3 -I -c "import sys; sys.path.insert(0,'v10_firmware/tools'); import make_eval_candidate as m; m.refuse_if_synthetic('$T1/v10_app.bin','ci_source_only')"
  run t1_build_deps bash verification/test_build_deps.sh "$XPACK" && { passmark "$LOGDIR/t1_build_deps.log" && ok "build-dependency regression (header/flags/LCD table; incremental == clean; Standard and DIAG)" || bad "build-dependency regression: exit 0 but no PASS marker"; }
  echo "BUILD CLASS: SYNTHETIC_SOURCE_ONLY (artifacts in $T1 are never release or evaluation material; checked above: make_app_image, make_eval_candidate guard, check_dist)"
fi
if has 2; then echo "== Tier 2: host regression (ASan/UBSan)"
  for t in $PLAIN; do if run "t2_$t" make -C v10_firmware "hosttest-$t" OUT=out/host; then
      if passmark "$LOGDIR/t2_$t.log"; then ok "hosttest-$t"; else bad "hosttest-$t: exit 0 but no PASS marker"; fi; fi; done
  VECDIR=v10_firmware/tests/vectors; HAVEVEC=0; ls $VECDIR/*.txt >/dev/null 2>&1 && HAVEVEC=1
  for t in $VECTOR; do
    if [ $HAVEVEC -eq 0 ]; then skip "hosttest-$t — behavioural vectors absent (regenerate locally from your stock body: v10_firmware/tests/emu_diff_*.py)"; continue; fi
    if run "t2_$t" make -C v10_firmware "hosttest-$t" OUT=out/host; then
      if passmark "$LOGDIR/t2_$t.log"; then ok "hosttest-$t (behavioural vectors in tests/vectors)"; else bad "hosttest-$t: exit 0 but no PASS marker"; fi; fi
  done
  for t in $NEEDSTOCK; do [ -z "$STOCK" ] && skip "$t — needs the private stock body (tier 4)"; done
  if [ -n "$STOCK" ] && ! has 4; then skip "stock-input host tests — add tier 4"; fi
fi
if has 3; then echo "== Tier 3: distribution verification (name/hash/content policy only; not a licensing review)"
  run t3_dist python3 -I v10_firmware/tools/check_dist.py && ok "check_dist.py (tracked tree)"
  run t3_dist_self python3 -I v10_firmware/tools/check_dist.py --selftest && ok "check_dist.py --selftest"
  run t3_relsum python3 -I verification/release_checksums.py --selftest && ok "release_checksums.py --selftest (release-specific manifests; frozen SHA256SUMS name reserved)"
  run t3_relsum_iso python3 -I verification/release_checksums.py --selftest-isolation && ok "release_checksums.py --selftest-isolation (no file outside its own temporary directory touched; concurrent invocations)"
  run t3_pyc python3 -m py_compile patcher/*.py tools/*.py reconstructed_firmware/tools/*.py v10_firmware/tools/*.py verification/*.py examples/*.py && ok "py_compile of project tools"
fi
if has 4; then echo "== Tier 4: complete local build with PRIVATE stock input"
  [ -n "$STOCK" ] && [ -f "$STOCK" ] || { bad "tier 4 needs --stock-body FILE"; STOCK=""; }
  if [ -n "$STOCK" ]; then
    got=$(sha256sum "$STOCK" | cut -d' ' -f1)
    if [ "$got" = 34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a ]; then ok "stock body is the pinned V2.0.5-III body"; else bad "stock body hash $got is not the pinned body"; STOCK=""; fi
  fi
  if [ -n "$STOCK" ]; then rm -rf v10_firmware/out/local_full; B="STOCK_BODY=$(readlink -f "$STOCK") OUT=out/local_full XPACK_DIR=$XPACK"
    run t4_all make -C v10_firmware $B all undef undef-app stack-check && ok "complete local build (generated stock-derived tables stay git-ignored)"
    if [ -f v10_firmware/out/local_full/v10_app.bin ]; then grep -aq DSO2512G-SYNTHETIC-LCD-PLACEHOLDER-NOT-FOR-RELEASE v10_firmware/out/local_full/v10_app.bin && bad "local_full v10_app.bin contains the synthetic sentinel" || ok "local_full v10_app.bin has no synthetic-build sentinel"; h=$(sha256sum v10_firmware/out/local_full/v10_app.bin | cut -d' ' -f1); echo "        v10_app.bin sha256 $h"
      if [ -n "$EXPECT" ]; then [ "$h" = "$EXPECT" ] && ok "v10_app.bin matches expected hash" || bad "v10_app.bin hash differs from expected $EXPECT"; fi; fi
    for t in $NEEDSTOCK; do case $t in hosttest) tgt=hosttest;; *) tgt=$t;; esac
      if run "t4_$t" make -C v10_firmware $tgt $B; then ok "$tgt (stock input)"; fi; done
  fi
fi
echo "== Tier 5: physical qualification — NOT AUTOMATED (docs/V10_NATIVE_EVALUATION_PLAN.md; requires Operator authorisation and backup/recovery qualification)"
echo; echo "tiers executed: $TIERS (tier 5 never automated; tiers not listed were not run)"
echo "summary: $PASS passed, $FAIL failed, $SKIP skipped"
[ $FAIL -eq 0 ] || { echo "VERIFY-DEV: FAILED (logs: $LOGDIR)"; exit 1; }
[ $SKIP -eq 0 ] || { printf 'SKIPPED:%b\n' "$SKIPPED_LIST"; echo "VERIFY-DEV: OK BUT INCOMPLETE (skips are not passes)"; exit 0; }
echo "VERIFY-DEV: ALL SELECTED TIERS OK"
