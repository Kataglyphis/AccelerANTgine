#!/usr/bin/env bash
# ci-python-bindings.sh - the Python wheels, GIL (cp3XY) and free-threaded (cp3XYt), each installed and tested.
set -euo pipefail

_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck disable=SC1091
source "${_SCRIPT_DIR}/ci-common.sh"
require_container_run

WORKSPACE_DIR="$(pwd)"
OUT_DIR="dist/python"
BUILD_ROOT="/tmp/kataglyphis-pywheels"
# The image's own X.Y, else the hub pin's: a Python upgrade needs no edit here.
PYTHON_VERSION="${PYTHON_MAJOR_MINOR:-$(sed -n 's/^PYTHON_VERSION=\([0-9]*\.[0-9]*\)\..*/\1/p' "$(antfrastructure_path linux/scripts/01-core/versions.env)")}"
COMPILER="clang"

ci_parse_value_options python-bindings "$@"

case "${COMPILER}" in
  clang) CC_BIN="clang"; CXX_BIN="clang++" ;;
  gcc) CC_BIN="gcc"; CXX_BIN="g++" ;;
  *) die "--compiler must be clang or gcc, got '${COMPILER}'" ;;
esac

command -v uv >/dev/null 2>&1 || die "uv is not on PATH; the family image ships it"
cd "${WORKSPACE_DIR}"
[[ "${OUT_DIR}" = /* ]] || OUT_DIR="${WORKSPACE_DIR}/${OUT_DIR}"
PROVER="${ANTFRASTRUCTURE_DIR}/linux/scripts/02-toolchain/python/free-threaded-wheel.py"
[[ -f "${PROVER}" ]] || die "missing ${PROVER}; the pinned ANTfrastructure predates the free-threaded prover"
DIST_NAME="kataglyphis-inference"
TAG="cp${PYTHON_VERSION//./}"

# The image's interpreters only: a download would test a Python no consumer of the image has.
find_python() {
  local request="$1" found
  found="$(UV_PYTHON_DOWNLOADS=never uv python find --system "${request}" 2>/dev/null)" ||
    die "no ${request} interpreter in this image (uv python find ${request})"
  printf '%s\n' "${found}"
}

# One wheel per ABI: build, install into its own venv, prove (free-threaded only), then run Test/python.
build_and_test() {
  local label="$1" request="$2" abi="$3"
  local python wheel venv
  python="$(find_python "${request}")"
  info "=== ${label}: ${python} ==="
  rm -rf "${OUT_DIR:?}/${label}"
  # scikit-build-core configures the whole project; Ninja because the module scanning needs it, sccache as every preset.
  CMAKE_GENERATOR=Ninja CC="${CC_BIN}" CXX="${CXX_BIN}" \
    uv build --wheel --python "${python}" --out-dir "${OUT_DIR}/${label}" \
    -C "build-dir=${BUILD_ROOT}/build-${label}" -C cmake.define.COMPILER_CACHE=sccache "${WORKSPACE_DIR}"

  local wheels=("${OUT_DIR}/${label}"/*-"${TAG}"-"${abi}"-linux_*.whl)
  [[ -f "${wheels[0]}" && ${#wheels[@]} -eq 1 ]] ||
    die "${label}: expected one *-${TAG}-${abi}-linux_*.whl in ${OUT_DIR}/${label}, found: $(ls "${OUT_DIR}/${label}")"
  wheel="${wheels[0]}"
  info "${label}: built $(basename "${wheel}")"
  python3 -I "${_SCRIPT_DIR}/check-python-stub.py" "${wheel}" ||
    die "${label}: the built _core.pyi differs from Bindings/python/kataglyphis_inference/_core.pyi"

  venv="${BUILD_ROOT}/venv-${label}"
  rm -rf "${venv}"
  uv venv --python "${python}" "${venv}"
  # Without its dependencies first, so the proof sees this wheel's modules and nothing else.
  uv pip install --python "${venv}/bin/python" --no-deps "${wheel}"
  if [[ "${abi}" == "${TAG}t" ]]; then
    "${venv}/bin/python" -I "${PROVER}" prove "${DIST_NAME}" || die "${label}: the free-threaded proof failed"
  fi
  uv export --locked --extra test --no-default-groups --no-emit-project \
    --output-file "${venv}/requirements-locked.txt" --project "${WORKSPACE_DIR}"
  uv pip install --python "${venv}/bin/python" --no-deps -r "${venv}/requirements-locked.txt"

  # From outside the tree, so the installed wheel is what imports, not a staged build.
  (cd "${BUILD_ROOT}" &&
    "${venv}/bin/python" -m pytest "${WORKSPACE_DIR}/Test/python" -v -p no:cacheprovider \
      -o "junit_family=xunit2" --junitxml="${WORKSPACE_DIR}/logs/python-${label}.xml") ||
    die "${label}: Test/python failed"
  # Its name keeps it out of the run above, which collects every test_*.py without the fetched model.
  (cd "${BUILD_ROOT}" &&
    KATAGLYPHIS_TEXT_CONTRACT_MODEL="${CONTRACT_MODEL}" "${venv}/bin/python" -m pytest \
      "${WORKSPACE_DIR}/Test/python/contract_text_generation.py" -v -p no:cacheprovider \
      -o "junit_family=xunit2" --junitxml="${WORKSPACE_DIR}/logs/python-contract-${label}.xml") ||
    die "${label}: the text-generation contract failed"
}

mkdir -p "${BUILD_ROOT}" "${WORKSPACE_DIR}/logs"
CONTRACT_MODEL="$(ci_fetch_llm_model "${WORKSPACE_DIR}")" || die "cannot fetch resources/models/llm.lock"
build_and_test gil "${PYTHON_VERSION}+gil" "${TAG}"
build_and_test free-threaded "${PYTHON_VERSION}t" "${TAG}t"
info "Python wheels in ${OUT_DIR}: $(cd "${OUT_DIR}" && ls -- */*.whl | tr '\n' ' ')"
