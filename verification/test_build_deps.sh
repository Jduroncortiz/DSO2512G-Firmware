#!/usr/bin/env bash
# Build-dependency regression (public, stock-free): proves that the native firmware Makefile rebuilds what it must and that incremental and clean builds agree.
# usage: test_build_deps.sh XPACK_DIR      Uses the SYNTHETIC placeholder LCD table (images are NOT equivalent to the real firmware; never flash).
# Works on a throw-away copy of v10_firmware/, so the working tree is never modified.
set -u -o pipefail
XPACK="${1:-}"; [ -x "$XPACK/bin/arm-none-eabi-gcc" ] || { echo "usage: $0 XPACK_DIR" >&2; exit 2; }
HERE="$(cd "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
mkdir -p "$T/v10_firmware" && cp "$HERE/toolchain.mk" "$T/" && (cd "$HERE/v10_firmware" && tar --exclude=./out --exclude=./stock_derived/generated -cf - .) | tar -xf - -C "$T/v10_firmware"
cd "$T/v10_firmware" || exit 2
python3 -I tools/make_stub_lcd_init.py "$T/stub/lcd_init_seq_stub.c" 2>/dev/null || { mkdir -p "$T/stub" && python3 -I tools/make_stub_lcd_init.py "$T/stub/lcd_init_seq_stub.c"; } || exit 2
STUB="$T/stub/lcd_init_seq_stub.c"; PASS=0; FAIL=0
ok() { PASS=$((PASS+1)); echo "ok      $*"; }; bad() { FAIL=$((FAIL+1)); echo "FAILED  $*"; }
# Every build invocation is checked HERE, before any count, hash or artifact is looked at: a failed build ends the test as FAILED (fail closed). Output stays in $BO.
mk() { local out="$1"; shift; BO=$(make LCD_INIT_SEQ="$STUB" XPACK_DIR="$XPACK" OUT="$out" "$@" lcd_bringup v10_app 2>&1); BRC=$?
  if [ "$BRC" -ne 0 ]; then bad "build failed (exit $BRC) for OUT=$out $*"; printf '%s\n' "$BO" | tail -n 12 | sed 's/^/        | /'; echo "$PASS checks, $FAIL failures"; exit 1; fi; }
ncomp() { grep -c ' -c ' <<<"$1"; }
sha() { sha256sum "$1" | cut -d' ' -f1; }
HDR=shared_f1c100s/include/lcd_ctrl.h; [ -f "$HDR" ] || { echo "missing $HDR"; exit 2; }

# 1. clean build, Standard
mk out/std; o=$BO
A=$(sha out/std/v10_app.bin); B=$(sha out/std/lcd_bringup.bin); NOBJ=$(find out/std -name '*.o' | wc -l); ok "clean Standard build ($NOBJ objects)"
# 2. no-op rebuild compiles nothing
mk out/std; o=$BO; [ "$(ncomp "$o")" = 0 ] && ok "no-op rebuild compiles nothing" || bad "no-op rebuild recompiled $(ncomp "$o") files"
# Self-test fault injection (used only by test_build_deps_negative.sh; inert unless the variable is set): break the build after the clean build, keeping its output on disk.
if [ "${STAGE5_DEPS_FAULT:-}" = break_header ]; then printf '\n#error stage5 injected build break\n' >> "$HDR"; fi
# 3. touching a header recompiles exactly the objects whose .d lists it
EXP=$(grep -l -F "$HDR" $(find out/std -name '*.d') | wc -l); sleep 1; touch "$HDR"; mk out/std; o=$BO
[ "$EXP" -ge 1 ] && [ "$(ncomp "$o")" = "$EXP" ] && ok "touching $HDR recompiled exactly its $EXP dependent objects" || bad "header touch: expected $EXP recompiles, saw $(ncomp "$o")"
[ "$(sha out/std/v10_app.bin)" = "$A" ] && ok "touch-only rebuild yields the identical v10_app.bin" || bad "touch-only rebuild changed v10_app.bin"
# 4. a real header edit (comment-only) is picked up and the incremental result equals a clean build of the same inputs
sleep 1; printf '\n/* stage5 dependency test */\n' >> "$HDR"; mk out/std; o=$BO
[ "$(ncomp "$o")" = "$EXP" ] && ok "header edit recompiled its $EXP dependents" || bad "header edit: expected $EXP recompiles, saw $(ncomp "$o")"
mk out/clean2; [ "$(sha out/std/v10_app.bin)" = "$(sha out/clean2/v10_app.bin)" ] && [ "$(sha out/std/lcd_bringup.bin)" = "$(sha out/clean2/lcd_bringup.bin)" ] && ok "incremental == clean (v10_app.bin, lcd_bringup.bin)" || bad "incremental and clean builds differ"
[ "$(sha out/std/v10_app.bin)" = "$A" ] && [ "$(sha out/std/lcd_bringup.bin)" = "$B" ] && ok "comment-only header edit leaves the binaries unchanged" || bad "comment-only edit changed a binary"
# 5. generated / replaceable source (the LCD table) is a dependency too
sleep 1; touch "$STUB"; mk out/std; o=$BO; [ "$(ncomp "$o")" -ge 1 ] && grep -q 'lcd_init_seq_stub' <<<"$o" && ok "touching the LCD table source recompiled it" || bad "LCD table change not picked up"
# 6. Standard vs DIAG: different EXTRA_CFLAGS in the same OUT directory rebuild everything; each equals its own clean build
mk out/std EXTRA_CFLAGS=-DV10_DIAG; o=$BO; [ "$(ncomp "$o")" = "$NOBJ" ] && ok "changing EXTRA_CFLAGS rebuilt all $NOBJ objects" || bad "flag change rebuilt $(ncomp "$o") of $NOBJ objects"
mk out/diag EXTRA_CFLAGS=-DV10_DIAG
[ "$(sha out/std/v10_app.bin)" = "$(sha out/diag/v10_app.bin)" ] && ok "DIAG incremental == DIAG clean" || bad "DIAG incremental differs from DIAG clean"
[ "$(sha out/diag/v10_app.bin)" != "$A" ] && ok "DIAG image differs from Standard image" || bad "DIAG image equals Standard image"
mk out/std; o=$BO; [ "$(ncomp "$o")" = "$NOBJ" ] && [ "$(sha out/std/v10_app.bin)" = "$A" ] && ok "returning to Standard flags rebuilds and restores the original Standard image" || bad "return to Standard flags failed"
echo "$PASS checks, $FAIL failures"; [ "$FAIL" = 0 ] && echo "BUILD-DEPS PASS"; [ "$FAIL" = 0 ]
