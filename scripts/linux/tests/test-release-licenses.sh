#!/usr/bin/env bash
# Runs ci-release.sh's license check over a stand-in install tree, tarball and AppImage; no real CPack package is read.
set -euo pipefail

# shellcheck source=suite-fixture.sh
source "$(dirname "${BASH_SOURCE[0]}")/suite-fixture.sh"
root=$SUITE_ROOT work=$SUITE_WORK
# A refused package ends the release script before it removes its comparison folder.
export TMPDIR="${work}"
hub="${ANTFRASTRUCTURE_DIR:-${root}/third_party/ANTfrastructure}"
eval "$(sed -n '/^verify_release_licenses() {/,/^}/p' "${root}/scripts/linux/ci-release.sh")"
info() { :; }
die() { printf '%s\n' "$*" >&2; exit 1; }
antfrastructure_path() { printf '%s\n' "${hub}/$1"; }
cmake() { mkdir -p "$4"; cp -a "${work}/install/." "$4/"; }

export WORKSPACE_DIR="${work}/project" PROJECT_NAME_META=Engine APP_ID=org.example.engine APPDIR_FIXTURE="${work}/payload"
texts=(Engine/LICENSE Engine/THIRD-PARTY-NOTICES.txt Engine/rust-crates/cxx/LICENSE-MIT onnxruntime/LICENSE onnxruntime/ThirdPartyNotices.txt)
mkdir -p "${WORKSPACE_DIR}/images"
printf 'png logo\n' > "${WORKSPACE_DIR}/images/logo.png"
printf 'svg logo\n' > "${WORKSPACE_DIR}/images/logo.svg"

# reset: an install tree and a payload that both carry every text and the logo.
reset() {
  local text icons="${APPDIR_FIXTURE}/usr/share/icons/hicolor"
  rm -rf "${work}/install" "${APPDIR_FIXTURE}" "${work}/build"
  for text in "${texts[@]}"; do
    mkdir -p "$(dirname "${work}/install/share/licenses/${text}")"
    printf 'text of %s\n' "${text}" > "${work}/install/share/licenses/${text}"
  done
  mkdir -p "${icons}/256x256/apps" "${icons}/scalable/apps" "${work}/build"
  cp -a "${work}/install/." "${APPDIR_FIXTURE}/usr/"
  cp "${WORKSPACE_DIR}/images/logo.png" "${icons}/256x256/apps/${APP_ID}.png"
  cp "${WORKSPACE_DIR}/images/logo.svg" "${icons}/scalable/apps/${APP_ID}.svg"
}
tarball() { tar -C "${APPDIR_FIXTURE}" -czf "${work}/build/engine.tar.gz" usr; }
appimage() {
  printf '#!/bin/sh\n[ "$*" = --appimage-extract ] && cp -a "$APPDIR_FIXTURE" squashfs-root\n' > "${work}/build/engine.AppImage"
  chmod +x "${work}/build/engine.AppImage"
}
check() { (verify_release_licenses "${work}/build") > "${work}/out" 2>&1; }

for format in tarball appimage; do
  reset; "${format}"
  suite_expect pass "a complete ${format} passes" check
  for text in "${texts[@]}"; do
    reset; rm "${APPDIR_FIXTURE}/usr/share/licenses/${text}"; "${format}"
    suite_expect fail "a ${format} without ${text} fails" check
  done
  for icon in 256x256/apps/${APP_ID}.png scalable/apps/${APP_ID}.svg; do
    reset; printf 'placeholder' > "${APPDIR_FIXTURE}/usr/share/icons/hicolor/${icon}"; "${format}"
    suite_expect fail "a ${format} whose ${icon##*.} icon is not the logo fails" check
  done
done

for text in Engine/LICENSE Engine/THIRD-PARTY-NOTICES.txt onnxruntime/LICENSE onnxruntime/ThirdPartyNotices.txt; do
  reset; rm "${work}/install/share/licenses/${text}" "${APPDIR_FIXTURE}/usr/share/licenses/${text}"; tarball
  suite_expect fail "an install tree without ${text} fails, although the package matches it" check
done

reset
suite_expect fail 'a build without a package fails' check
suite_finish release-licenses
