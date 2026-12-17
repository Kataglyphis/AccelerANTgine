#!/usr/bin/env bash
# ci-web.sh - the browser build: the hub's pinned emsdk, the web-release preset, ORT Web and the model staged beside it, the golden test.
set -euo pipefail

_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck disable=SC1091
source "${_SCRIPT_DIR}/ci-common.sh"
require_container_run
[[ $# -eq 0 ]] || ci_unknown_argument "$1"
cd "${KATAGLYPHIS_REPO_ROOT}"

# One emsdk for ORT Web and this module: the hub's pin, its archives verified before they unpack.
antfrastructure_source linux/scripts/03-media/build/onnxruntime/build/lib/emsdk-pin.sh
ort_emsdk_load_pins
EMSDK_DIR="${KATAGLYPHIS_REPO_ROOT}/.cache/emsdk"
if ! ort_emsdk_ready "${EMSDK_DIR}"; then
  rm -rf "${EMSDK_DIR}"
  git init -q "${EMSDK_DIR}"
  git -C "${EMSDK_DIR}" fetch -q --depth 1 https://github.com/emscripten-core/emsdk "${ORT_EMSDK_COMMIT}"
  git -C "${EMSDK_DIR}" checkout -q FETCH_HEAD
  ort_emsdk_install "${EMSDK_DIR}"
fi
# shellcheck disable=SC1091
source "${EMSDK_DIR}/emsdk_env.sh"

rm -rf build-web
cmake --preset web-release
cmake --build --preset web-release

SITE="${KATAGLYPHIS_REPO_ROOT}/build-web/site"
python3 -I "$(antfrastructure_path linux/scripts/lib/stage-ort-web.py)" --out "${SITE}"
python3 -I "$(antfrastructure_path linux/scripts/lib/mirror-app-models.py)" --out "${SITE}" \
  --model models/models.lock deim_dfine_n_coco.onnx

# The decoder the golden suite uses, so both read the same pixels.
FRAME="${KATAGLYPHIS_REPO_ROOT}/build-web/two_cats.rgba"
gst-launch-1.0 -q filesrc location=third_party/ModelANT/contracts/fixtures/two_cats.png ! pngdec ! videoconvert \
  ! video/x-raw,format=RGBA ! filesink "location=${FRAME}"
WEB_SITE="${SITE}" WEB_FRAME="${FRAME}" WEB_GOLDEN="${KATAGLYPHIS_REPO_ROOT}/Test/golden/two_cats_cpu.json" \
  "${EMSDK_NODE}" --test Test/web/golden.test.mjs
info "The site is in ${SITE}; serve it with: python3 -m http.server -d build-web/site"
