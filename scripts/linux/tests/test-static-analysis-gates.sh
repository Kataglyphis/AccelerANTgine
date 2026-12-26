#!/usr/bin/env bash
# run-static-analysis-format.sh over stand-in tools in a scratch Git tree: this repo's wiring; the hub tests the gates themselves.
set -u

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
export ANTFRASTRUCTURE_DIR="${ANTFRASTRUCTURE_DIR:-${root}/third_party/ANTfrastructure}"
# shellcheck source=third_party/ANTfrastructure/linux/scripts/tests/analysis-tools-fixture.sh
source "${ANTFRASTRUCTURE_DIR}/linux/scripts/tests/analysis-tools-fixture.sh"
logs="${ANALYSIS_TREE}/logs/code-quality"

make_tree() {
  analysis_tree Src/engine.cpp Test/engine_test.cpp Bindings/api.cpp cmake/options.c CMakeLists.txt build-scan-build/CMakeCache.txt
  printf 'module;\nexport module kataglyphis.engine;\n' > "${ANALYSIS_TREE}/Src/engine_module.cpp"
  printf 'build*/\nscan-build-reports/\nlogs/\n' > "${ANALYSIS_TREE}/.gitignore"
  git -C "${ANALYSIS_TREE}" init -q
  t_git_commit "${ANALYSIS_TREE}"
}
analyse() { analysis_run bash "${root}/scripts/linux/run-static-analysis-format.sh" --build-dir build "$@"; }
analyse_new() { make_tree; analyse "$@"; }
calls() { cat "${ANALYSIS_FIXTURE}/calls"; }

t_case "a clean tree passes, and each tool reads this repo's roots"
STUB_IWYU_SUGGESTS=Src/engine.cpp t_assert_ok analyse_new
t_assert_eq "Bindings/api.cpp Src/engine.cpp Src/engine_module.cpp Test/engine_test.cpp cmake/options.c" "$(analysis_files clang-format)"
t_assert_eq "Src/engine.cpp Src/engine_module.cpp" "$(analysis_files clang-tidy)"
t_assert_eq "Src/engine.cpp Test/engine_test.cpp" "$(analysis_files iwyu_tool)" "IWYU cannot read a module unit"
t_assert_no_grep "${ANALYSIS_FIXTURE}/calls" " -fix"
t_assert_contains "$(cat "${logs}/clang-tidy.txt")" "bugprone-integer-division"
t_assert_contains "$(cat "${ANALYSIS_FIXTURE}/out")" "IWYU: 1 file(s) with include suggestions"
t_assert_contains "$(cat "${logs}/iwyu.txt")" "should remove these lines"

t_case "scan-build analyses the library in a tree of its own from the Clang debug preset"
t_assert_contains "$(calls)" "cmake --preset linux-debug-clang -B build-scan-build "
t_assert_contains "$(calls)" "cmake --build build-scan-build --target AccelerANTgine"

t_case "a scan-build finding fails"
STUB_SCAN_BUG=1 t_assert_fails analyse_new

t_case "without a compile database --build-dir is configured first"
make_tree
rm -rf -- "${ANALYSIS_TREE}/build"
analyse
t_assert_contains "$(calls)" "cmake --preset linux-debug-clang -B build "

t_case "the GCC leg refuses a changed Src too"
make_tree
printf 'int engine() { return 2; }\n' > "${ANALYSIS_TREE}/Src/engine.cpp"
t_assert_fails analyse --compiler gcc
t_assert_contains "$(cat "${ANALYSIS_FIXTURE}/out")" "sources-unchanged: FAILED"

t_case "a tool that rewrites Src fails"
analysis_stub clang-tidy <<< 'echo "// rewritten" >> Src/engine.cpp'
t_assert_fails analyse_new
t_assert_contains "$(cat "${ANALYSIS_FIXTURE}/out")" "sources-unchanged: FAILED"

t_summary
