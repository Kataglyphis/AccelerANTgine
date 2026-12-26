#!/usr/bin/env bash
# FFmpeg's sources from a Windows GPU build reach the release: the candidate workflow's own upload path, then the hub's collector with release.yml's own options.
set -euo pipefail

# shellcheck source=suite-fixture.sh
source "$(dirname "${BASH_SOURCE[0]}")/suite-fixture.sh"
root=$SUITE_ROOT work=$SUITE_WORK
collector="${root}/third_party/ANTfrastructure/linux/scripts/06-packaging/collect-release-assets.sh"

step="$(sed -n "/- name: Upload FFmpeg's sources for the release/,/if-no-files-found:/p" "${root}/.github/workflows/windows-gpu-candidates.yml")"
sed -n '/^      collect: |$/,$p' "${root}/.github/workflows/release.yml" | sed -n 's/^        //p' > "${work}/collect.options"
name="$(sed -n 's/^ *name: \([^ ].*source-offer.*\)$/\1/p' <<<"${step}")"
path="$(sed -n 's/^ *path: //p' <<<"${step}")"
path="${path//'${{ steps.prep.outputs.workspace }}'/ws}"
path="${path//'${{ matrix.vendor }}'/amd}"

built="${work}/ws/dist/windows-x64-gpu-amd/packages"
mkdir -p "${built}/source-offer" "${work}/artifacts/${name:-none}"
printf 'package' > "${built}/app.zip"
printf 'source' > "${built}/source-offer/ffmpeg-9.tar.xz"
printf '{"sources": [{"file": "share/sources/ffmpeg/ffmpeg-9.tar.xz", "sha256": "%s"}]}\n' \
  "$(sha256sum < "${built}/source-offer/ffmpeg-9.tar.xz" | cut -d' ' -f1)" > "${built}/source-offer/ffmpeg-sources.json"

# upload-artifact keeps what lies below the last folder without a wildcard.
upload() {
  local parent="${path%/*}" found
  if [[ "${path}" != *'*'* ]]; then parent="${path}"; fi
  for found in "${work}"/${path}; do
    if [[ -d "${found}" && "${found}" == "${work}/${parent}" ]]; then found="${found}/."; fi
    cp -R "${found}" "${work}/artifacts/${name}/"
  done
}

suite_expect pass 'the workflow uploads the folder with the sources' upload
suite_expect pass 'the release collects from the uploads' \
  bash "${collector}" --options "${work}/collect.options" "${work}/artifacts" "${work}/release"
suite_expect pass 'the release has the archive' cmp "${built}/source-offer/ffmpeg-9.tar.xz" "${work}/release/ffmpeg-9.tar.xz"
suite_expect pass 'the release has the list of the sources' test -s "${work}/release/ffmpeg-sources.json"
suite_expect fail 'the upload holds no package' test -e "${work}/release/app.zip"
suite_finish 'GPU source offer'
