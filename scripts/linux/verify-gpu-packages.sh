#!/usr/bin/env bash
# Verify finished GPU packages against the image's ONNX Runtime and the locked model; the hub has the checks, this script knows the layout.
set -euo pipefail

if [[ $# -ne 3 ]]; then echo 'usage: verify-gpu-packages.sh PACKAGE_DIR nvidia|amd ARCH' >&2; exit 2; fi
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
exec bash "${ANTFRASTRUCTURE_DIR:-$repo/third_party/ANTfrastructure}/linux/scripts/06-packaging/verify-gpu-packages.sh" \
  --at 'tar=*' --lib usr/lib/accelerantgine --notices usr/share/licenses/onnxruntime \
  --plugin-notices usr/share/licenses/AccelerANTgine/third-party/onnxruntime-ep-amdgpu \
  --models usr/share/accelerantgine/models --lock "$repo/models/models.lock" \
  --program usr/bin/AccelerANTgine_demo --program usr/lib/accelerantgine/AccelerANTgine_demo \
  "$2" "$3" "$1"/*.tar.gz "$1"/*.deb "$1"/*.AppImage
