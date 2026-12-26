#!/usr/bin/env bash
# run-static-analysis-format.sh - format, clang-tidy, scan-build, unchanged Src/Test; a missing tool is red (third_party/ANTfrastructure/docs/shared-script-libraries.md#the-third-bucket-a-gate-that-could-not-run); not GCC tidy/scan-build or _deps/third_party findings.
set -euo pipefail

_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck disable=SC1091
source "${_SCRIPT_DIR}/ci-common.sh"
require_container_run

# antfrastructure_path (via ci-common.sh) honours the ANTFRASTRUCTURE_DIR override; the directive lets shellcheck see the knobs read there.
# shellcheck source=third_party/ANTfrastructure/linux/scripts/lib/code-quality.sh
source "$(antfrastructure_path linux/scripts/lib/code-quality.sh)"
antfrastructure_source linux/scripts/01-core/gates.sh
antfrastructure_source linux/scripts/01-core/tool-checks.sh

BUILD_DIR="build"
COMPILER="clang"
CLANG_DEBUG_PRESET="linux-debug-clang"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --build-dir) BUILD_DIR="${2:-}"; shift 2 ;;
    --compiler) COMPILER="${2:-}"; shift 2 ;;
    --clang-debug-preset) CLANG_DEBUG_PRESET="${2:-}"; shift 2 ;;
    *) die "Unknown argument: $1" ;;
  esac
done

# Report only: an in-place -fix rewrote the checkout CI then built, tested and shipped.
CODE_QUALITY_CLANG_TIDY_FIX=false
# Which checks a project tolerates is its own decision, so they stay here.
CODE_QUALITY_CLANG_TIDY_ARGS=(
  "-checks=-readability-convert-member-functions-to-static,-readability-redundant-declaration,-misc-const-correctness"
  -header-filter=^Src/
)

# Without the excludes the walk grades ANTfrastructure itself.
CODE_QUALITY_CMAKE_FORMAT_CONFIG=".cmake-format.yaml"
CODE_QUALITY_CMAKE_SEARCH_ROOT="."
CODE_QUALITY_CMAKE_EXCLUDE_PATHS=('./build*/*' './.venv/*' './third_party/*')

# Every hand-written C/C++ root, so the format gate grades the files Windows' Get-ProjectCppFiles lists.
FORMAT_ROOTS=(Src Test Bindings cmake)

# The library's default bootstrap pins the cmake-format version, so a verdict cannot move under a new release.
code_quality_ensure_cmake_format

# Every tool up front, the missing ones named together.
require_tools cmake cmake-format clang-format clang-tidy scan-build clang++ iwyu_tool

# Every analysis runs, failures are recorded, and assert_gates decides once.
gate_reset "static-analysis"

run_gate cmake-format code_quality_gate_cmake_format
run_gate clang-format code_quality_gate_clang_format "${FORMAT_ROOTS[@]}"

# clang-tidy -fix is off, so any change under Src or Test here is a tool rewriting the checkout.
check_sources_unchanged() {
  info "git diff --exit-code -- Src Test"
  git -c safe.directory="$(pwd)" diff --exit-code -- Src Test
}

run_clang_tidy() {
  if [[ ! -f "${BUILD_DIR}/compile_commands.json" ]]; then
    cmake --preset "${CLANG_DEBUG_PRESET}" -B "${BUILD_DIR}" -D CMAKE_EXPORT_COMPILE_COMMANDS=ON
  fi
  # quality-report.toml declares this log as the clang-tidy artifact metric.
  code_quality_gate_clang_tidy "${BUILD_DIR}" logs/code-quality/clang-tidy.txt Src
}

if [[ "${COMPILER}" == "clang" ]]; then
  run_gate scan-build code_quality_gate_scan_build "${CLANG_DEBUG_PRESET}" AccelerANTgine "${BUILD_DIR}-scan-build" scan-build-reports
  run_gate clang-tidy run_clang_tidy
  # Report only (owner, hub CON295 (a)): suggestions stay green, a unit IWYU could not read is red.
  run_gate iwyu code_quality_gate_iwyu "${BUILD_DIR}" logs/code-quality/iwyu.txt Src Test
else
  # A GCC compile_commands.json carries module flags clang-tidy cannot parse (AGENTS.md section 4).
  info "Skipping clang-tidy and scan-build for compiler='${COMPILER}' (clang-only analyses)."
fi
run_gate sources-unchanged check_sources_unchanged

assert_gates
