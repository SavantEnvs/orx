#!/usr/bin/env bash
#
# mayhem/test.sh — orx ships no runnable unit-test suite, so the oracle is mayhem/tests/orx_selftest.c
# (built by build.sh with normal flags): known-answer checks on the config parser, the command
# interpreter, the string/UTF-8 parsers and text layout. Each check prints PASS/FAIL; any missing
# check (e.g. the program did nothing) counts as failed.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
: "${SRC:=/mayhem}"
cd "$SRC"

EXPECTED=29

emit_ctrf() {
  local tool="$1" passed="$2" failed="$3" skipped="${4:-0}" pending="${5:-0}" other="${6:-0}"
  local tests=$(( passed + failed + skipped + pending + other ))
  cat > "${CTRF_REPORT:-$SRC/ctrf-report.json}" <<JSON
{
  "results": {
    "tool": { "name": "$tool" },
    "summary": {
      "tests": $tests,
      "passed": $passed,
      "failed": $failed,
      "pending": $pending,
      "skipped": $skipped,
      "other": $other
    }
  }
}
JSON
  printf 'CTRF {"results":{"tool":{"name":"%s"},"summary":{"tests":%d,"passed":%d,"failed":%d,"pending":%d,"skipped":%d,"other":%d}}}\n' \
    "$tool" "$tests" "$passed" "$failed" "$pending" "$skipped" "$other"
  [ "$failed" -eq 0 ]
}

BIN="$SRC/mayhem/out/bin/orx_selftest"
if [ ! -x "$BIN" ]; then
  echo "missing $BIN — run mayhem/build.sh first" >&2
  emit_ctrf orx-selftest 0 "$EXPECTED"
  exit 1
fi

scratch=$(mktemp -d)
out=$(cd "$scratch" && "$BIN" 2>/dev/null)
rc=$?
rm -rf "$scratch"
echo "$out" | grep -E '^(PASS|FAIL) ' || true
passed=$(echo "$out" | grep -c '^PASS ' || true)
failed=$(echo "$out" | grep -c '^FAIL ' || true)
missing=$(( EXPECTED - passed - failed ))
[ "$missing" -gt 0 ] && failed=$(( failed + missing ))
[ "$rc" -ne 0 ] && [ "$failed" -eq 0 ] && failed=1
emit_ctrf orx-selftest "$passed" "$failed"
