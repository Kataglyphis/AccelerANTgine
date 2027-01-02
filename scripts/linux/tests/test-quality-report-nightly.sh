#!/usr/bin/env bash
# The nightly quality report finds the test, coverage and clang-tidy reports it grades; a missing one only reads "not collected".
set -euo pipefail

# shellcheck source=suite-fixture.sh
source "$(dirname "${BASH_SOURCE[0]}")/suite-fixture.sh"
root=$SUITE_ROOT work=$SUITE_WORK

rows_read_the_nightly_run() {
  python3 -I - "${root}/quality-report.toml" > "${work}/out" 2>&1 <<'PY'
import sys
import tomllib

with open(sys.argv[1], "rb") as handle:
    rows = tomllib.load(handle)["artifact"]
elsewhere = [f"{row['kind']} {row['name']}: {row.get('workflow')}" for row in rows if row.get("workflow") != "nightly.yml"]
sys.exit("\n".join(elsewhere) if elsewhere or not rows else 0)
PY
}
suite_expect pass 'every artifact row names the nightly run, where the report job runs' rows_read_the_nightly_run

# A red lane uploads its reports too, so the job must also run after one.
report_follows_the_lane() {
  sed -n '/^  code-quality:$/,/^$/p' "${root}/.github/workflows/nightly.yml" > "${work}/out"
  grep -Eq '^    needs: \[.*\blinux-x64\b.*\]$' "${work}/out" || return 1
  grep -Fq '    if: ${{ !cancelled() && ' "${work}/out"
}
suite_expect pass 'the report starts after the Linux x64 lane, green or red' report_follows_the_lane

suite_finish quality-report-nightly
echo 'nightly quality report: all cases passed'
