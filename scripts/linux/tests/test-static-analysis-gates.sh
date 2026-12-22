#!/usr/bin/env bash
# run-static-analysis-format.sh against stub tools in a scratch Git tree: this repo's wiring; the hub tests the gates themselves.
set -euo pipefail

# shellcheck source=suite-fixture.sh
source "$(dirname "${BASH_SOURCE[0]}")/suite-fixture.sh"
root=$SUITE_ROOT work=$SUITE_WORK
hub="${root}/third_party/ANTfrastructure"

# The hub with its formatter bootstraps replaced, so only this project's gate logic runs.
mkdir -p "${work}/hub/linux/scripts/lib"
ln -s "${hub}/linux/scripts/01-core" "${work}/hub/linux/scripts/01-core"
for file in "${hub}"/linux/scripts/lib/*; do ln -s "${file}" "${work}/hub/linux/scripts/lib/"; done
rm "${work}/hub/linux/scripts/lib/code-quality.sh"
cat > "${work}/hub/linux/scripts/lib/code-quality.sh" <<SH
source "${hub}/linux/scripts/lib/code-quality.sh"
code_quality_ensure_cmake_format() { :; }
code_quality_run_cmake_format() { :; }
code_quality_require_pinned_clang_format() { :; }
code_quality_check_clang_format() { CODE_QUALITY_CLANG_FORMAT_DEVIATIONS=0; }
code_quality_prepare_compile_db() { CODE_QUALITY_COMPILE_DB_DIR="\$1"; }
code_quality_cleanup_compile_db() { :; }
SH

# Stub tools; STUB_LOG records each call, and the STUB_* knobs plant a finding or a rewrite.
mkdir -p "${work}/bin"
for tool in cmake-format clang-format clang++; do
  printf '#!/usr/bin/env bash\nexit 0\n' > "${work}/bin/${tool}"
done
cat > "${work}/bin/clang-tidy" <<'SH'
#!/usr/bin/env bash
echo "clang-tidy $*" >> "${STUB_LOG}"
if [[ "${STUB_TIDY_REWRITES:-0}" == 1 ]]; then echo '// rewritten' >> Src/engine.cpp; fi
echo "$(pwd)/Src/engine.cpp:3:5: warning: suspicious division [bugprone-integer-division]"
echo '1 warning generated.' >&2
SH
cat > "${work}/bin/iwyu_tool" <<'SH'
#!/usr/bin/env bash
echo "iwyu_tool $*" >> "${STUB_LOG}"
# A real driver reports every unit it read; the hub's verdict is red for a requested unit missing from the log.
for unit in "$@"; do case "${unit}" in *.cpp) echo "(${unit} has correct #includes/fwd-decls)" ;; esac; done
echo "$(pwd)/Src/engine.cpp should remove these lines:"
echo "The full include-list for $(pwd)/Src/engine.cpp:"
SH
cat > "${work}/bin/scan-build" <<'SH'
#!/usr/bin/env bash
echo "scan-build $*" >> "${STUB_LOG}"
out='' bugs=0
while [[ "$1" == -* ]]; do
  case "$1" in
    -o|--exclude) [[ "$1" == -o ]] && out="$2"; shift ;;
    --status-bugs) bugs=1 ;;
  esac
  shift
done
CC=/stub/ccc-analyzer CXX=/stub/c++-analyzer "$@" || exit
[[ -n "${out}" ]] || exit 0
mkdir -p "${out}/run"
: > "${out}/run/report-1.plist"
[[ "${STUB_SCAN_BUG:-0}" == 1 && "${bugs}" == 1 ]] && exit 1
exit 0
SH
cat > "${work}/bin/cmake" <<'SH'
#!/usr/bin/env bash
echo "cmake $*" >> "${STUB_LOG}"
# A configure into an existing tree would find nothing left to compile.
if [[ "$1" == --preset && "$3" == -B && -e "$4" ]]; then echo "stale scan tree $4" >&2; exit 1; fi
exit 0
SH
chmod +x "${work}/bin/"*

make_tree() {
  rm -rf -- "${work}/tree"
  mkdir -p "${work}/tree/Src" "${work}/tree/Test" "${work}/tree/build" "${work}/tree/build-scan-build"
  : > "${work}/tree/build-scan-build/CMakeCache.txt"
  printf 'int engine() { return 1; }\n' > "${work}/tree/Src/engine.cpp"
  printf 'module;\nexport module kataglyphis.engine;\n' > "${work}/tree/Src/engine_module.cpp"
  printf 'int test() { return 0; }\n' > "${work}/tree/Test/engine_test.cpp"
  printf 'cmake_minimum_required(VERSION 3.30)\n' > "${work}/tree/CMakeLists.txt"
  printf '[]\n' > "${work}/tree/build/compile_commands.json"
  printf 'build/\nbuild-scan-build/\nscan-build-reports/\nlogs/\n' > "${work}/tree/.gitignore"
  git -C "${work}/tree" init -q
  git -C "${work}/tree" add -A
  git -C "${work}/tree" -c user.name=t -c user.email=t@example.invalid commit -qm fixture
}
analyse_tree() {
  : > "${work}/calls"
  (cd "${work}/tree" && env PATH="${work}/bin:${PATH}" ANTFRASTRUCTURE_DIR="${work}/hub" STUB_LOG="${work}/calls" "$@" \
    bash "${root}/scripts/linux/run-static-analysis-format.sh" --build-dir build) >"${work}/out" 2>&1
}
analyse() {
  make_tree
  analyse_tree "$@"
}
expect() { SUITE_OUTPUT_LINES=30 suite_expect "$1" "$2" analyse "${@:3}"; }

expect pass 'a clean tree with analysed units passes'
grep -qw -- '-fix' < <(grep '^clang-tidy ' "${work}/calls") && fail 'clang-tidy ran with -fix'
grep -q 'bugprone-integer-division' "${work}/tree/logs/code-quality/clang-tidy.txt" 2>/dev/null \
  || fail 'the clang-tidy findings did not reach logs/code-quality/clang-tidy.txt'
grep -q '^cmake --preset linux-debug-clang -B build-scan-build ' "${work}/calls" || fail 'the scan tree is not the clang debug preset in a tree of its own'
grep -q '^cmake --build build-scan-build --target AccelerANTgine$' "${work}/calls" || fail 'scan-build does not build the library target'

grep -q 'Src/engine.cpp' < <(grep '^iwyu_tool ' "${work}/calls") || fail 'IWYU did not read the plain unit'
grep -q 'engine_module.cpp' < <(grep '^iwyu_tool ' "${work}/calls") && fail 'IWYU was handed a module unit it cannot read'
grep -q 'IWYU: 1 file(s) with include suggestions' "${work}/out" || fail 'the IWYU suggestions are not reported'
grep -q 'should remove these lines' "${work}/tree/logs/code-quality/iwyu.txt" 2>/dev/null \
  || fail 'the IWYU report did not reach logs/code-quality/iwyu.txt'

expect fail 'a scan-build finding fails' STUB_SCAN_BUG=1
expect fail 'a tool rewriting Src fails' STUB_TIDY_REWRITES=1
grep -q 'sources-unchanged: FAILED' "${work}/out" || fail 'the rewrite was not caught by sources-unchanged'

make_tree
rm -rf -- "${work}/tree/build"
analyse_tree || fail 'a tree without a compile database is not configured first'
grep -q '^cmake --preset linux-debug-clang -B build ' "${work}/calls" || fail 'the missing compile database is not written into --build-dir'

make_tree
printf 'int engine() { return 2; }\n' > "${work}/tree/Src/engine.cpp"
rc=0
(cd "${work}/tree" && env PATH="${work}/bin:${PATH}" ANTFRASTRUCTURE_DIR="${work}/hub" STUB_LOG="${work}/calls" \
  bash "${root}/scripts/linux/run-static-analysis-format.sh" --build-dir build --compiler gcc) >"${work}/out" 2>&1 || rc=$?
[[ "${rc}" -ne 0 ]] && grep -q 'sources-unchanged: FAILED' "${work}/out" \
  || fail "the GCC leg must also refuse a changed Src (exit ${rc})"

suite_finish static-analysis
echo 'static-analysis gates: all cases passed'
