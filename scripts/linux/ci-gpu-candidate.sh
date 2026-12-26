#!/usr/bin/env bash
# Build a GPU package candidate without claiming hardware verification.
set -euo pipefail

# shellcheck disable=SC1091
source "$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)/ci-common.sh"
require_container_run

vendor="${GPU_VENDOR:?GPU_VENDOR must select nvidia or amd}"
arch="$(uname -m)"
case "${vendor}:${arch}" in
  nvidia:x86_64|nvidia:aarch64) provider=cuda ort=/usr/local/lib/onnxruntime-gpu/lib ;;
  # The rocm image has no GPU ONNX Runtime: AMD's plugin module loads into the CPU build.
  amd:x86_64) provider=migraphx ort=/usr/local/lib/onnxruntime-cpu/lib ;;
  *) printf 'Unsupported GPU vendor and architecture: %s %s\n' "${vendor}" "${arch}" >&2; exit 2 ;;
esac
hub=third_party/ANTfrastructure
# proof ARG...: the lane proves that it uploads the very packages it checked; a build by hand needs no proof.
proof() { [[ "${GPU_PRODUCER_PROOF:-0}" != 1 ]] || python3 -I "${hub}/shared/python/gpu_producer_proof.py" "$@"; }
if [[ "${GPU_PRODUCER_PROOF:-0}" == 1 ]]; then
  case "${GPU_ARCH:?GPU_ARCH is required}:${arch}" in
    x64:x86_64|arm64:aarch64) ;;
    *) echo 'GPU proof architecture does not match the container' >&2; exit 1 ;;
  esac
fi
bash "${hub}/linux/scripts/06-packaging/check-gpu-image-runtime.sh" "${provider}"
export LD_LIBRARY_PATH="${ort}${LD_LIBRARY_PATH:+:${LD_LIBRARY_PATH}}"
bash scripts/linux/ci-release.sh --ort-variant "${vendor}" --no-flatpak --build-release-dir build-gpu
proof capture build-gpu build-gpu/.producer-before.json
bash scripts/linux/verify-gpu-packages.sh build-gpu "${vendor}" "${arch}"
proof seal build-gpu build-gpu/producer-proof.json --before build-gpu/.producer-before.json
