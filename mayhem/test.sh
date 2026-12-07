#!/usr/bin/env bash
# mayhem/test.sh — runs upstream's own unit-test suites (CppUTestTests, CppUTestExtTests) built by
# mayhem/build.sh with normal flags, and reports their pass/fail counts as CTRF. Counts come from
# the runner's own summary line ("OK (N tests, R ran, ...)" / "Errors (F failures, N tests, R ran, ...)"),
# so a runner that prints nothing fails.
set -uo pipefail
[ -n "${SOURCE_DATE_EPOCH:-}" ] || unset SOURCE_DATE_EPOCH
cd "$SRC"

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

passed=0 failed=0 skipped=0
for runner in _build/tests/tests/CppUTest/CppUTestTests _build/tests/tests/CppUTestExt/CppUTestExtTests; do
  if [ ! -x "$runner" ]; then
    echo "missing test runner $runner (mayhem/build.sh should have built it)" >&2
    failed=$((failed + 1)); continue
  fi
  out=$(cd "$(dirname "$runner")" && "./$(basename "$runner")" 2>&1); rc=$?
  summary=$(printf '%s\n' "$out" | grep -E '^(OK|Errors) \(' | tail -1)
  echo "$runner: rc=$rc ${summary:-<no summary line>}"
  if [[ "$summary" =~ ^OK\ \(([0-9]+)\ tests,\ ([0-9]+)\ ran,\ [0-9]+\ checks,\ ([0-9]+)\ ignored ]]; then
    ran=${BASH_REMATCH[2]} ign=${BASH_REMATCH[3]}
    if [ "$rc" -eq 0 ] && [ "$ran" -gt 0 ]; then passed=$((passed + ran)); skipped=$((skipped + ign))
    else failed=$((failed + 1)); fi
  elif [[ "$summary" =~ ^Errors\ \(([0-9]+)\ failures?,\ ([0-9]+)\ tests,\ ([0-9]+)\ ran,\ [0-9]+\ checks,\ ([0-9]+)\ ignored ]]; then
    f=${BASH_REMATCH[1]} ran=${BASH_REMATCH[3]} ign=${BASH_REMATCH[4]}
    failed=$((failed + f)); passed=$((passed + ran - f)); skipped=$((skipped + ign))
    printf '%s\n' "$out" | grep -B2 -A4 'Failure in\|error:' | head -60
  else
    printf '%s\n' "$out" | tail -20
    failed=$((failed + 1))
  fi
done
emit_ctrf "cpputest" "$passed" "$failed" "$skipped"
