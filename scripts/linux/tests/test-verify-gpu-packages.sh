#!/usr/bin/env bash
# verify-gpu-packages.sh and CPack's hook name the right places of our packages; the checks behind them are the hub's, with tests of their own.
set -euo pipefail
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)"
# shellcheck source=third_party/ANTfrastructure/linux/scripts/tests/gpu-package-fixture.sh
source "${ANTFRASTRUCTURE_DIR:-$repo/third_party/ANTfrastructure}/linux/scripts/tests/gpu-package-fixture.sh"
GPU_FIXTURE_AT=([tar]=AccelerANTgine-1.0-Linux [deb]='' [appimage]='')
GPU_FIXTURE_PLACE=([lib]=usr/lib/accelerantgine [notices]=usr/share/licenses/onnxruntime
  [plugin]=usr/share/licenses/AccelerANTgine/third-party/onnxruntime-ep-amdgpu [models]=usr/share/accelerantgine/models)
GPU_FIXTURE_PROGRAMS=(usr/bin/AccelerANTgine_demo usr/lib/accelerantgine/AccelerANTgine_demo)
gpu_fixture_start
gpu_fixture_repo "$repo" models/models.lock
packages="${GPU_FIXTURE}/packages"
check() { bash "${GPU_FIXTURE}/repo/scripts/linux/verify-gpu-packages.sh" "$packages" "$vendor" x86_64; }

t_case 'complete AMD packages pass, and every place of the layout counts'
vendor=amd GPU_FIXTURE_FORMATS=(deb)
gpu_fixture_places_count amd

t_case 'CPack checks the AppImage it has just made the same way'
cat > "${GPU_FIXTURE}/repo/CMakeLists.txt" <<'CMAKE'
cmake_minimum_required(VERSION 3.24)
project(hook NONE)
set(CMAKE_SYSTEM_PROCESSOR x86_64)
set(CMAKE_INSTALL_LIBDIR lib)
set(_gpu_wheels "$ENV{ORT_CHAIN_WHEEL_DIR}")
set(_gpu_strip strip)
foreach(KATAGLYPHIS_ORT_VARIANT amd nvidia)
  configure_file("${TEMPLATE}" "${KATAGLYPHIS_ORT_VARIANT}.cmake" @ONLY)
endforeach()
CMAKE
t_assert_ok cmake -S "${GPU_FIXTURE}/repo" -B "${GPU_FIXTURE}/hook" "-DTEMPLATE=${repo}/cmake/VerifyGpuAppImage.cmake.in"
hook() { env -u ORT_CHAIN_WHEEL_DIR cmake "-DCPACK_PACKAGE_FILES=${packages}/$1" "-DCPACK_GENERATOR=$2" -P "${GPU_FIXTURE}/hook/${vendor}.cmake"; }
t_assert_ok hook app.AppImage AppImage
gpu_fixture_changed "${GPU_FIXTURE_PLACE[plugin]}/provenance.txt"
gpu_fixture_pack appimage
t_assert_contains "$(hook app.AppImage AppImage 2>&1)" "is not the plugin root's"
t_assert_fails hook app.AppImage AppImage
t_assert_ok hook app.deb DEB
t_assert_contains "$(hook app.deb AppImage 2>&1)" 'CPack did not supply a finished GPU AppImage'

t_case 'complete NVIDIA packages pass, and every place counts in every format'
vendor=nvidia GPU_FIXTURE_FORMATS=(tar deb appimage)
gpu_fixture_places_count nvidia
t_assert_ok hook app.AppImage AppImage

t_case 'the demo programs are the same in every package, and the DEB is for the target'
GPU_FIXTURE_FORMATS=(deb appimage)
gpu_fixture_refused 'The programs are not those of the first package' gpu_fixture_changed "${GPU_FIXTURE_PROGRAMS[0]}"
gpu_fixture_pack deb Architecture=arm64
t_assert_contains "$(check 2>&1)" 'DEB Architecture is "arm64", not amd64'

t_case 'a wrong call is refused'
t_assert_rc 2 bash "$repo/scripts/linux/verify-gpu-packages.sh" "$packages" nvidia
t_summary
