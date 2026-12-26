#!/usr/bin/env bash
# Build-dependency regression for the legacy Track B build (arm_build g3, the R8.1 extension). Stock-free; works on a throw-away copy of the tree parts it needs.
# usage: test_build_deps_arm.sh XPACK_DIR
set -u -o pipefail
XPACK="${1:-}"; [ -x "$XPACK/bin/arm-none-eabi-gcc" ] || { echo "usage: $0 XPACK_DIR" >&2; exit 2; }
HERE="$(cd "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd -P)"
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
for d in arm_build reconstructed_firmware/gen3_pcb1011; do mkdir -p "$T/$d"; (cd "$HERE/$d" && tar --exclude=./out -cf - .) | tar -xf - -C "$T/$d"; done; cp "$HERE/toolchain.mk" "$T/"
cd "$T/arm_build" || exit 2
PASS=0; FAIL=0; ok() { PASS=$((PASS+1)); echo "ok      $*"; }; bad() { FAIL=$((FAIL+1)); echo "FAILED  $*"; }
# Every build invocation is checked HERE, before any count, hash or artifact is looked at: a failed build ends the test as FAILED (fail closed). Output stays in $BO.
mk() { BO=$(make XPACK_DIR="$XPACK" "$@" g3 2>&1); BRC=$?
  if [ "$BRC" -ne 0 ]; then bad "build failed (exit $BRC) for: make $*"; printf '%s\n' "$BO" | tail -n 12 | sed 's/^/        | /'; echo "$PASS checks, $FAIL failures"; exit 1; fi; }; ncomp() { grep -c ' -c ' <<<"$1"; }; sha() { sha256sum "$1" | cut -d' ' -f1; }
G=../reconstructed_firmware/gen3_pcb1011; HDR=$G/gen3_cmd.h
mk; o=$BO
A=$(sha out/g3.elf); B=$(sha out/g3_ext_full.bin); NOBJ=$(ls out/*.o | wc -l); ok "clean g3 build ($NOBJ objects)"
mk; o=$BO; [ "$(ncomp "$o")" = 0 ] && ok "no-op rebuild compiles nothing" || bad "no-op rebuild recompiled $(ncomp "$o") files"
# Self-test fault injection (used only by test_build_deps_negative.sh; inert unless the variable is set): break the build after the clean build, keeping its output on disk.
if [ "${STAGE5_DEPS_FAULT:-}" = break_header ]; then printf '\n#error stage5 injected build break\n' >> "$HDR"; fi
EXP=$(grep -l -F "$HDR" out/*.d | wc -l); sleep 1; touch "$HDR"; mk; o=$BO
[ "$EXP" -ge 1 ] && [ "$(ncomp "$o")" = "$EXP" ] && ok "touching gen3_cmd.h recompiled exactly its $EXP dependent objects" || bad "header touch: expected $EXP recompiles, saw $(ncomp "$o")"
sleep 1; printf '\n/* stage5 dependency test */\n' >> "$HDR"; mk; o=$BO; [ "$(ncomp "$o")" = "$EXP" ] && ok "header edit recompiled its $EXP dependents" || bad "header edit: expected $EXP recompiles, saw $(ncomp "$o")"
cp -r out out_inc; rm -rf out; mk
[ "$(sha out/g3.elf)" = "$(sha out_inc/g3.elf)" ] && [ "$(sha out/g3_ext_full.bin)" = "$(sha out_inc/g3_ext_full.bin)" ] && ok "incremental == clean (g3.elf, g3_ext_full.bin)" || bad "incremental and clean builds differ"
[ "$(sha out/g3.elf)" = "$A" ] && [ "$(sha out/g3_ext_full.bin)" = "$B" ] && ok "comment-only header edit leaves the binaries unchanged" || bad "comment-only edit changed a binary"
CCP="$XPACK/bin/arm-none-eabi-gcc"
mk CC="$CCP -DSTAGE5_FLAGTEST=1"; o=$BO; [ "$(ncomp "$o")" = "$NOBJ" ] && ok "changing the compiler command rebuilt all $NOBJ objects" || bad "flag change rebuilt $(ncomp "$o") of $NOBJ objects"
[ "$(sha out/g3.elf)" = "$A" ] && ok "an unused -D leaves the image byte-identical" || bad "image changed with an unused -D"
mk; o=$BO; [ "$(ncomp "$o")" = "$NOBJ" ] && [ "$(sha out/g3.elf)" = "$A" ] && ok "returning to the default flags rebuilds and restores the image" || bad "return to default flags failed"
sleep 1; touch ld/gen3_ext.ld; mk; o=$BO; [ "$(ncomp "$o")" = 0 ] && grep -q ' -T ld/gen3_ext.ld' <<<"$o" && [ "$(sha out/g3.elf)" = "$A" ] && ok "touching a linker script relinks without recompiling; image identical" || bad "linker-script change not picked up"
echo "$PASS checks, $FAIL failures"; [ "$FAIL" = 0 ] && echo "BUILD-DEPS-ARM PASS"; [ "$FAIL" = 0 ]
