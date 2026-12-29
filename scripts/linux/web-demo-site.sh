#!/usr/bin/env bash
# web-demo-site.sh <stable|develop> <site dir>: writes the browser demo's site into a new or empty folder, its page in app/, and checks it in headless Chrome. See docs/source/webassembly.rst
set -euo pipefail

_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck disable=SC1091
source "${_SCRIPT_DIR}/ci-common.sh"
require_container_run

[[ $# -eq 2 && "$1" =~ ^(stable|develop)$ ]] || die "usage: web-demo-site.sh <stable|develop> <site dir>"
CHANNEL="$1"
SITE="$2"
# An older site's leftovers would be published, and somebody else's files are not ours to remove.
[[ -z "$(ls -A -- "${SITE}" 2>/dev/null)" ]] || die "${SITE} is not empty"
mkdir -p "${SITE}/app"
APP="$(cd "${SITE}/app" && pwd)"
cd "${KATAGLYPHIS_REPO_ROOT}"
OXIDANT="${KATAGLYPHIS_REPO_ROOT}/third_party/OxidANT"

# Every platform's crates: the license stager below reads them offline.
cargo fetch --locked --manifest-path "${OXIDANT}/Cargo.toml"
# OxidANT's script checks ModelANT's contract on the module; it finds its own root and hub only without this repo's.
PKG="$(mktemp -d)"
env -u KATAGLYPHIS_REPO_ROOT -u ANTFRASTRUCTURE_DIR bash "${OXIDANT}/scripts/linux/vision-core-web.sh" "${PKG}"
mkdir -p "${APP}"/{vision,javascript,sample,licenses,css,fonts,names}
cp "${PKG}/kataglyphis_vision_core_web.js" "${PKG}/kataglyphis_vision_core_web_bg.wasm" "${APP}/vision/"

cp Web/index.html Web/{app,detector-worker,language,texts}.mjs images/logo.svg "${APP}/"
cp Web/site-index.html "${SITE}/index.html"
cp Web/app.css "$(antfrastructure_path shared/web/css/brand.css)" "${APP}/css/"
cp "$(antfrastructure_path shared/web/javascript/ort-web-loader.mjs)" "$(antfrastructure_path shared/web/javascript/sky-compass.js)" "${APP}/javascript/"
cp "$(antfrastructure_path shared/config)"/coco-classes.{de,fr}.txt "${APP}/names/"
# The brand font as the docs sites serve it: no visitor's address goes to a font host.
THEME="$(antfrastructure_path third_party/DocumANTation/sphinx-kataglyphis-theme/sphinx_kataglyphis/_static)"
cp "${THEME}/css/fonts.css" "${APP}/css/"
cp "${THEME}/fonts/"* "${APP}/fonts/"
cp third_party/ModelANT/contracts/fixtures/{two_cats.jpg,LICENSE,NOTICE} "${APP}/sample/"
cp LICENSE "${APP}/licenses/AccelerANTgine.LICENSE"
cp "${OXIDANT}/LICENSE" "${APP}/licenses/OxidANT.LICENSE"

# Without -I: it imports the module beside it.
python3 -B "$(antfrastructure_path linux/scripts/06-packaging/stage-cargo-licenses.py)" \
  --workspace "${OXIDANT}" --root-package kataglyphis_vision_core_web --target wasm32-unknown-unknown \
  --policy "${OXIDANT}/packaging/cargo-license-policy.json" --output-dir "${APP}/licenses/cargo"
python3 -I "$(antfrastructure_path linux/scripts/lib/stage-ort-web.py)" --out "${APP}"
python3 -I "$(antfrastructure_path linux/scripts/lib/mirror-app-models.py)" --out "${APP}" \
  --model models/models.lock deim_dfine_n_coco.onnx

VERSION="$(bash "$(antfrastructure_path linux/scripts/02-toolchain/rust/version_util.sh)" --file-version CMakeLists.txt)"
# The container's user does not own CI's checkout, and git refuses such a one without this.
COMMIT="$(git -c safe.directory='*' rev-parse --short=9 HEAD)"
# After everything it lists: the page's data from the CLI's own config, and one page naming each license text.
python3 -I "${_SCRIPT_DIR}/web_demo_data.py" --app "${APP}" --config resources/configs/inference_config.toml \
  --channel "${CHANNEL}" --version "${VERSION}" --commit "${COMMIT}"

node --test Test/web/texts.test.mjs
# Last: a demo that does not find the native boxes is never published.
WEB_DEMO_APP="${APP}" node --test Test/web/demo.test.mjs
info "The ${CHANNEL} demo is in ${SITE}"
