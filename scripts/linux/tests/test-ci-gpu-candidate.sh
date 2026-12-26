#!/usr/bin/env bash
# The build script checks the image first, builds the vendor's packages, and proves that the bytes it checked are the ones it leaves.
set -euo pipefail

# shellcheck source=suite-fixture.sh
source "$(dirname "${BASH_SOURCE[0]}")/suite-fixture.sh"
hub=third_party/ANTfrastructure
workspace="${SUITE_WORK}/workspace"
export TEST_CALLS="${SUITE_WORK}/calls" SUITE_OUTPUT_LINES=5
mkdir -p "${SUITE_WORK}/bin" "${workspace}/${hub}/shared"
cp -R "${SUITE_ROOT}/${hub}/shared/python" "${SUITE_ROOT}/${hub}/shared/contracts" "${workspace}/${hub}/shared/"
cat > "${SUITE_WORK}/bin/uname" <<'STUB'
#!/bin/bash
printf '%s\n' "${TEST_ARCH:?}"
STUB
cat > "${SUITE_WORK}/bin/bash" <<'STUB'
#!/bin/bash
printf '%s\n' "$*" >> "${TEST_CALLS:?}"
case "$1" in
  */check-gpu-image-runtime.sh) exit "${IMAGE_FAIL:-0}" ;;
  scripts/linux/ci-release.sh)
    printf 'with %s\n' "${LD_LIBRARY_PATH%%:*}" >> "${TEST_CALLS}"
    mkdir -p build-gpu
    for format in deb tar.gz AppImage; do printf '%s' "${format}" > "build-gpu/engine.${format}"; done ;;
  scripts/linux/verify-gpu-packages.sh)
    if [[ "${TEST_CHANGE:-0}" == 1 ]]; then printf 'other bytes' > build-gpu/engine.deb; fi
    exit "${PACKAGES_FAIL:-0}" ;;
  *) exit 1 ;;
esac
STUB
chmod +x "${SUITE_WORK}/bin/"*
export PATH="${SUITE_WORK}/bin:${PATH}"

# build VENDOR ARCH [NAME=VALUE...]: one run in the workspace, with what an earlier run left there.
build() {
  : > "${TEST_CALLS}"
  (cd "${workspace}" && env GPU_VENDOR="$1" TEST_ARCH="$2" "${@:3}" /usr/bin/bash "${SUITE_ROOT}/scripts/linux/ci-gpu-candidate.sh") >"${SUITE_WORK}/out" 2>&1
}
fresh() { rm -rf "${workspace}/build-gpu"; build "$@"; }
# calls PROVIDER VENDOR ARCH LIBRARIES: the image check comes before the build, and the package check after it.
calls() {
  diff - "${TEST_CALLS}" <<EXPECTED
${hub}/linux/scripts/06-packaging/check-gpu-image-runtime.sh $1
scripts/linux/ci-release.sh --ort-variant $2 --no-flatpak --build-release-dir build-gpu
with $4
scripts/linux/verify-gpu-packages.sh build-gpu $2 $3
EXPECTED
}
built() { grep -q ci-release.sh "${TEST_CALLS}"; }

suite_expect pass 'NVIDIA x64 builds' fresh nvidia x86_64
suite_expect pass 'in this order, with the GPU ONNX Runtime' calls cuda nvidia x86_64 /usr/local/lib/onnxruntime-gpu/lib
suite_expect pass 'NVIDIA arm64 builds' fresh nvidia aarch64
suite_expect pass 'AMD x64 builds' fresh amd x86_64
suite_expect pass 'in this order, with the CPU ONNX Runtime that loads the plugin' calls migraphx amd x86_64 /usr/local/lib/onnxruntime-cpu/lib
suite_expect 2 'AMD arm64 is refused' fresh amd aarch64
suite_expect 2 'a CPU build is refused' fresh cpu x86_64
suite_expect fail 'a wrong image is refused' fresh amd x86_64 IMAGE_FAIL=1
suite_expect fail 'and no long build starts' built
suite_expect fail 'a refused package fails the build' fresh nvidia x86_64 PACKAGES_FAIL=1

run=(GPU_PRODUCER_PROOF=1 GPU_ARCH=x64 GITHUB_REPOSITORY=Kataglyphis/AccelerANTgine GITHUB_SHA="$(printf 'a%.0s' {1..40})" GITHUB_RUN_ID=17 GITHUB_RUN_ATTEMPT=2)
proven() {
  (cd "${workspace}" && env GPU_VENDOR=nvidia "${run[@]}" python3 -I "${hub}/shared/python/gpu_producer_proof.py" verify build-gpu build-gpu/producer-proof.json) >"${SUITE_WORK}/out" 2>&1
}
suite_expect pass 'the lane builds with a proof' fresh nvidia x86_64 "${run[@]}"
suite_expect pass 'and the proof holds for the upload' proven
suite_expect fail 'a second build never replaces the proof' build nvidia x86_64 "${run[@]}"
suite_expect fail 'a package that the check changed is refused' fresh nvidia x86_64 "${run[@]}" TEST_CHANGE=1
suite_expect fail 'and leaves no proof' proven
suite_expect fail 'a refused package leaves no proof either' fresh nvidia x86_64 "${run[@]}" PACKAGES_FAIL=1
suite_expect fail 'so the upload stops' proven
suite_expect fail 'a proof for another architecture is refused' fresh nvidia x86_64 "${run[@]}" GPU_ARCH=arm64
suite_expect fail 'and no long build starts' built
suite_finish 'GPU candidate'
