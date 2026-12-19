#!/usr/bin/env bash
# Package verification.   usage:  verify_package.sh XPACK_DIR [STOCK_APP_IMAGE.bin]
#   XPACK_DIR            xPack arm-none-eabi-gcc 14.2.1-1.1 installation (relative or absolute)
#   STOCK_APP_IMAGE.bin  OPTIONAL: your own V2.0.5-III application image (flash 0x30000, 0x9E400 bytes = 32-byte header + body).
#                        Without it, every check that needs stock input is reported as SKIPPED (not as passed).
# Every command's exit status is checked explicitly; test success needs BOTH exit status 0 and the expected marker line.
# Logs: $LOGDIR (default: <package>/verification/logs). No firmware is modified; build outputs go to arm_build/out and v10_firmware/out.
set -u -o pipefail
START_DIR="$PWD"
abspath() { ( cd "$(dirname -- "$1")" 2>/dev/null && printf '%s/%s\n' "$(pwd -P)" "$(basename -- "$1")" ); }
[ $# -ge 1 ] || { echo "usage: $0 XPACK_DIR [STOCK_APP_IMAGE.bin]" >&2; exit 2; }
X="$(abspath "$1")" || X=""; STOCK=""
[ -n "${2:-}" ] && { STOCK="$(abspath "$2")" || STOCK=""; [ -f "$STOCK" ] || { echo "VERIFY: FAILED: stock image not found: $2 (resolved from $START_DIR)" >&2; exit 2; }; }
HERE="$(cd "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)" || exit 2
cd "$HERE" || exit 2
LOGDIR="${LOGDIR:-$HERE/verification/logs}"; mkdir -p "$LOGDIR" || exit 2
[ -x "$X/bin/arm-none-eabi-gcc" ] || { echo "VERIFY: FAILED: no $X/bin/arm-none-eabi-gcc (XPACK_DIR must point to xPack GCC 14.2.1-1.1; given: $1)" >&2; exit 2; }
PASS=0; FAIL=0; SKIP=0; SKIPPED_LIST=""
ok()   { PASS=$((PASS+1)); printf 'ok      %s\n' "$*"; }
skip() { SKIP=$((SKIP+1)); SKIPPED_LIST="$SKIPPED_LIST\n  - $*"; printf 'SKIPPED %s\n' "$*"; }
bad()  { FAIL=$((FAIL+1)); printf 'FAILED  %s\n' "$*"; }
# run NAME CMD...  : runs CMD with stdout+stderr in $LOGDIR/NAME.log; returns CMD's exit status; prints the log tail on failure
run() {
  local name="$1"; shift; local log="$LOGDIR/$name.log"
  "$@" >"$log" 2>&1; local rc=$?
  if [ $rc -ne 0 ]; then bad "$name (exit status $rc)"; echo "        command: $*"; echo "        log: $log (last lines follow)"; tail -n 15 "$log" | sed 's/^/        | /'; fi
  return $rc
}
# marker NAME REGEX : the named log must ALSO contain the success marker (exit status 0 alone is not enough)
marker() { if grep -Eq "$2" "$LOGDIR/$1.log"; then return 0; else bad "$1: exit status 0 but expected marker '$2' not found"; echo "        log: $LOGDIR/$1.log"; return 1; fi; }
chk_hash() { local f="$1" exp="$2" got; [ -f "$f" ] || { bad "$f missing"; return 1; }; got=$(sha256sum "$f" | cut -d' ' -f1)
  if [ "$got" = "$exp" ]; then ok "hash $f"; else bad "hash $f: got $got, expected $exp (build outputs are bit-exact only with xPack GCC 14.2.1-1.1)"; return 1; fi; }
echo "package: $HERE"; echo "toolchain: $X ($("$X/bin/arm-none-eabi-gcc" --version | head -n1))"
case "$("$X/bin/arm-none-eabi-gcc" --version | head -n1)" in *14.2.1*) ;; *) echo "NOTE: compiler is not 14.2.1; hash checks of build outputs may legitimately fail";; esac

echo "== 1. checksum manifest"
if run checksums sha256sum -c SHA256SUMS; then ok "SHA256SUMS ($(wc -l < SHA256SUMS) files)"; fi

echo "== 2. Track B: R8.1 extension (needs no stock input)"
run build_g3 make -C arm_build g3 XPACK_DIR="$X" && ok "make -C arm_build g3"
run build_g3_default make -C arm_build XPACK_DIR="$X" && ok "make -C arm_build (default target = g3)"
run build_minimal make -C arm_build minimal XPACK_DIR="$X" && ok "make -C arm_build minimal"
chk_hash arm_build/out/g3.elf 268e949ece60046d4672f24c9bc1bc53f0444363ba3269fc84e09a9dd3414c3a
chk_hash arm_build/out/g3_ext_full.bin 09262f5b4596deef39828116142973cd61d9f85332804d2c9095fcf0b61a5efc
chk_hash arm_build/out/minimal.bin 1a3b9e2e99f36df5834552715fe89c549f83e9833555db648ebdce73330886d5
chk_hash manifests/r8_1/gen3_append.bin ef810aaa0df8051290b44a92277433dd910f68de2d1306970ce63b30a939d21a
chk_hash manifests/r8_1/gen3_v205III.manifest.json 79ed0d8e3f02042c9dfc334202cb1d1c3074d27746b2e3c18edb71cd3123e134
echo "== 3. Track B host tests"
if run hosttest_g3 make -C arm_build hosttest-g3 && marker hosttest_g3 '^ALL GEN3 HOST TESTS PASS$'; then ok "make -C arm_build hosttest-g3"; fi

TMP="$(mktemp -d)" || exit 2; trap 'rm -rf "$TMP"' EXIT
echo "== 4. Track A (needs a stock-derived LCD init table generated from YOUR stock body)"
if [ -n "$STOCK" ]; then
  if [ "$(stat -c %s "$STOCK")" != 648192 ]; then bad "stock image size $(stat -c %s "$STOCK") is not 648192 (0x9E400)"; else
    tail -c +33 "$STOCK" > "$TMP/body.bin"
    chk_hash "$TMP/body.bin" 34ea72acf71454fb8a9170666cfd148e84dbccf53305fc79a118c25b59f6be9a && ok "stock body is the pinned V2.0.5-III body"
  fi
  if [ -f "$TMP/body.bin" ]; then
    run build_v10 make -C v10_firmware XPACK_DIR="$X" STOCK_BODY="$TMP/body.bin" && ok "make -C v10_firmware (table generated locally)"
    run v10_undef make -C v10_firmware undef XPACK_DIR="$X" STOCK_BODY="$TMP/body.bin" && marker v10_undef 'no undefined symbols' && ok "v10 undefined-symbol check"
    chk_hash v10_firmware/out/lcd_bringup.elf c0a8e684771595565d55a85fd61a524ddf2b69826e01d8db9e292c47b92c381b
    chk_hash v10_firmware/out/lcd_bringup.bin 00fbd7c28235eca747ee7d5a31c5c06ab5aced7a5c5bf98755ab753790f58cdb
    mkdir -p v10_firmware/out
    if run v10_hosttest make -C v10_firmware hosttest STOCK_BODY="$TMP/body.bin" && marker v10_hosttest '^ALL V10 HOST TESTS PASS$'; then ok "make -C v10_firmware hosttest"; fi
    if run v10_hosttest_r5 make -C v10_firmware hosttest-r5 STOCK_BODY="$TMP/body.bin" && marker v10_hosttest_r5 '^ALL R5 HOST TESTS PASS$'; then ok "make -C v10_firmware hosttest-r5"; fi
  fi
else
  skip "Track A build (make -C v10_firmware) — needs STOCK_APP_IMAGE to generate the LCD init table"
  skip "Track A undefined-symbol check, lcd_bringup hash checks and host tests (hosttest, hosttest-r5) — same reason"
fi
echo "== 5. Reproduction of the frozen R8.1 patch from YOUR stock application image"
if [ -n "$STOCK" ] && [ -f "$TMP/body.bin" ]; then
  if run mk_patch python3 -I patcher/mk_gen3_patch.py --body "$TMP/body.bin" --elf arm_build/out/g3.elf --bin arm_build/out/g3_ext_full.bin --nm "$X/bin/arm-none-eabi-nm" --out-dir "$TMP/patch"; then
    chk_hash "$TMP/patch/gen3_append.bin" ef810aaa0df8051290b44a92277433dd910f68de2d1306970ce63b30a939d21a
    chk_hash "$TMP/patch/gen3_v205III.manifest.json" 79ed0d8e3f02042c9dfc334202cb1d1c3074d27746b2e3c18edb71cd3123e134
  fi
  if run fwpatch python3 -I patcher/fwpatch.py apply --base "$STOCK" --header-size 32 --manifest manifests/r8_1/gen3_v205III.manifest.json --payload-dir manifests/r8_1 --out "$TMP/app.bin" --report "$TMP/rep.json"; then
    chk_hash "$TMP/app.bin" 033aa815bafd6924f9a089df3c14e5eedb47b7460b867003c104add901219c9c && ok "frozen R8.1 application reproduced"
  fi
  if run verify_patch python3 -I patcher/verify_gen3_patch.py "$STOCK" manifests/r8_1/gen3_v205III.manifest.json manifests/r8_1 && marker verify_patch '^ALL PASS$'; then ok "verify_gen3_patch.py"; fi
else
  skip "regeneration of payload/manifest from stock body (mk_gen3_patch.py) — needs STOCK_APP_IMAGE"
  skip "reproduction of the frozen application hash 033aa815…9c9c (fwpatch.py apply) — needs STOCK_APP_IMAGE"
  skip "verify_gen3_patch.py — needs STOCK_APP_IMAGE"
fi
echo
echo "summary: $PASS passed, $FAIL failed, $SKIP skipped"
if [ $FAIL -ne 0 ]; then echo "VERIFY: FAILED ($FAIL check(s); logs in $LOGDIR)"; exit 1; fi
if [ $SKIP -ne 0 ]; then printf 'SKIPPED CHECKS (stock input not supplied):%b\n' "$SKIPPED_LIST"; echo "VERIFY: OK BUT INCOMPLETE — no failures, $SKIP check(s) skipped; supply STOCK_APP_IMAGE for the full verification"; exit 0; fi
echo "VERIFY: ALL OK (every check ran)"; exit 0
