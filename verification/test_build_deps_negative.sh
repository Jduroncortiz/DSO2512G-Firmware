#!/usr/bin/env bash
# Negative regression for the dependency tests: a FAILED build must make the regression FAIL, never pass through retained (stale) output.
# usage: test_build_deps_negative.sh XPACK_DIR
# Runs each dependency script with STAGE5_DEPS_FAULT=break_header, which appends '#error' to a header after the clean build (whose binaries stay on disk), and requires:
# non-zero exit, a 'build failed' report, no PASS marker, and no 'ok' line for any check that follows the broken build.
set -u -o pipefail
XPACK="${1:-}"; [ -x "$XPACK/bin/arm-none-eabi-gcc" ] || { echo "usage: $0 XPACK_DIR" >&2; exit 2; }
HERE="$(cd "$(dirname -- "${BASH_SOURCE[0]}")" && pwd -P)"; PASS=0; FAIL=0
ok() { PASS=$((PASS+1)); echo "ok      $*"; }; bad() { FAIL=$((FAIL+1)); echo "FAILED  $*"; }
for s in test_build_deps.sh test_build_deps_arm.sh; do
  o=$(STAGE5_DEPS_FAULT=break_header bash "$HERE/$s" "$XPACK" 2>&1); rc=$?
  [ $rc -ne 0 ] && ok "$s exits non-zero when a build fails (exit $rc)" || bad "$s exited 0 although the build was broken"
  grep -q 'FAILED  build failed' <<<"$o" && ok "$s reports the failed build" || bad "$s did not report the failed build"
  grep -Eq 'PASS$' <<<"$o" && bad "$s printed a PASS marker for a broken build" || ok "$s prints no PASS marker"
  # nothing after the failure may be reported as ok: the last ok line must precede the 'build failed' line
  last_ok=$(grep -n '^ok ' <<<"$o" | tail -1 | cut -d: -f1); fail_at=$(grep -n 'FAILED  build failed' <<<"$o" | head -1 | cut -d: -f1)
  [ -n "$fail_at" ] && [ "${last_ok:-0}" -lt "$fail_at" ] && ok "$s reports no passing check after the broken build" || bad "$s reported a passing check after the broken build"
done
echo "$PASS checks, $FAIL failures"; [ "$FAIL" = 0 ] && echo "BUILD-DEPS-NEGATIVE PASS"; [ "$FAIL" = 0 ]
