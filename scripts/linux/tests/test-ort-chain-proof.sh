#!/usr/bin/env bash
# Feeds fixture GenAI prefixes to the header search and its proof; ANTfrastructure's own suite covers the proof itself.
set -euo pipefail

root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
work="$(mktemp -d)"
trap 'rm -rf -- "${work}"' EXIT
failures=0

# Usage: verdict_of VERDICT WHAT ARGS...: runs genai on ARGS and counts a verdict other than VERDICT.
verdict_of() {
  local verdict="$1" what="$2"
  shift 2
  if genai "$@"; then got=accepted; else got=refused; fi
  if [[ "${got}" != "${verdict}" ]]; then
    echo "FAIL: ${what}: ${got}, expected ${verdict}" >&2
    cat "${work}/output" >&2
    failures=$((failures + 1))
  else
    echo "ok: ${what}"
  fi
}

# CMake wraps an error at a column the temp path's length moves, so a phrase is matched on one folded line.
folded_output() { tr -s ' \n' '  ' < "${work}/output"; }

cat > "${work}/genai.cmake" <<'CMAKE'
include("${MODULE}")
accelerantgine_find_chain_genai("${ROOT}" include_dir)
message(STATUS "GENAI-INCLUDE=${include_dir}")
CMAKE
genai() {
  cmake "-DMODULE=${root}/cmake/OrtPackageVariant.cmake" "-DROOT=$1" "-DCMAKE_SYSTEM_NAME=$2" -P "${work}/genai.cmake" \
    >"${work}/output" 2>&1
}
genai_root() {  # <dir> <library path under it> <bytes>: a GenAI prefix with its header and one library
  mkdir -p "$1/include" "$(dirname "$1/$2")"
  : > "$1/include/ort_genai_c.h"
  printf '%b' "$3" > "$1/$2"
}
genai_root "${work}/genai-chain" lib/libonnxruntime-genai.so 'ELF\0/opt/onnxruntime-genai/build/Linux/Release/_deps/dlib-src/dlib/matrix.h\0'
genai_root "${work}/genai-pip" lib/libonnxruntime-genai.so 'ELF\0/home/runner/work/onnxruntime-genai/src/generators.cpp\0'
genai_root "${work}/genai-win" bin/onnxruntime-genai.dll 'MZ\0C:\\temp\\onnx-genai-src\\src\\generators.cpp\0'
genai_root "${work}/genai-vendor" lib/onnxruntime-genai.dll 'MZ\0C:\\vendor\\genai\\generators.cpp\0'
mkdir -p "${work}/genai-headless/include" && : > "${work}/genai-headless/include/ort_genai_c.h"

verdict_of accepted 'a Linux chain GenAI' "${work}/genai-chain" Linux
[[ "$(folded_output)" == *"GENAI-INCLUDE=${work}/genai-chain/include"* ]] \
  || { echo 'FAIL: a chain GenAI must hand back its header dir' >&2; failures=$((failures + 1)); }
verdict_of refused 'a Linux GenAI built anywhere else' "${work}/genai-pip" Linux
[[ "$(folded_output)" == *'ONNX Runtime GenAI:'* ]] \
  || { echo 'FAIL: a foreign GenAI must be named as GenAI' >&2; failures=$((failures + 1)); }
verdict_of accepted 'a Windows chain GenAI in bin' "${work}/genai-win" Windows
verdict_of refused 'a vendor Windows GenAI' "${work}/genai-vendor" Windows
verdict_of refused 'a GenAI header without its library' "${work}/genai-headless" Linux
verdict_of refused 'no GenAI header at all' "${work}/absent" Linux

[[ "${failures}" -eq 0 ]] || { echo "${failures} chain-proof case(s) failed" >&2; exit 1; }
echo 'chain-only GenAI proof: all cases passed'
