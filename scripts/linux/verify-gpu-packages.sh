#!/usr/bin/env bash
# Verify finished GPU packages against the image's ONNX Runtime sources and the locked model.
set -euo pipefail

if [[ $# -ne 2 ]]; then echo 'usage: verify-gpu-packages.sh PACKAGE_DIR nvidia|amd' >&2; exit 2; fi
case "$2" in
  nvidia) kind=cuda ;;
  amd) kind=migraphx ;;
  *) echo 'Unsupported GPU variant' >&2; exit 2 ;;
esac
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
hub="${ANTFRASTRUCTURE_DIR:-$repo/third_party/ANTfrastructure}"
# shellcheck source=/dev/null
source "$hub/linux/scripts/06-packaging/ort-runtime-bundle.sh"
# shellcheck source=/dev/null
source "$hub/linux/scripts/06-packaging/ort-package-proof.sh"
# shellcheck source=/dev/null
source "$hub/linux/scripts/lib/gpu-profile-env.sh"
tarball="$(gpu_package_only tarball "$1"/*.tar.gz)"
deb="$(gpu_package_only DEB "$1"/*.deb)"
appimage="$(gpu_package_only AppImage "$1"/*.AppImage)"
work="$(mktemp -d)"
trap 'rm -rf -- "$work"' EXIT
programs=(usr/bin/AccelerANTgine_demo usr/lib/accelerantgine/AccelerANTgine_demo)

# Usage: package_prefix tar|deb|appimage; prints the directory that holds usr, which a tarball may put below one of its own.
package_prefix() {
  local -a tops
  if [[ "$1" != tar ]]; then printf '%s\n' "$GPU_PACKAGE_ROOT"; return 0; fi
  mapfile -d '' -t tops < <(find "$GPU_PACKAGE_ROOT" -mindepth 1 -maxdepth 1 -print0)
  [[ ${#tops[@]} -eq 1 && -d ${tops[0]} ]] || { echo 'Tarball must have one top-level directory' >&2; return 1; }
  printf '%s\n' "${tops[0]%/usr}"
}

# Usage: verify_package tar|deb|appimage FILE; the programs must also be the same bytes in every format.
verify_package() {
  local prefix program sums
  gpu_package_open "$1" "$2" "$work"
  prefix="$(package_prefix "$1")"
  for program in "${programs[@]}"; do
    ort_package_require_program "$GPU_PACKAGE_ROOT" "$prefix/$program"
  done
  ort_package_verify_gpu_tree --reject-invalid --plugin-notices "$prefix/usr/share/licenses/AccelerANTgine/third-party/onnxruntime-ep-amdgpu" \
    "$kind" "$GPU_PACKAGE_ROOT" "$prefix/usr/lib/accelerantgine" "$prefix/usr/share/licenses/onnxruntime" libonnxruntime.so.1
  python3 -I "$hub/shared/python/verify_locked_files.py" --root "$GPU_PACKAGE_ROOT" --directory "$prefix/usr/share/accelerantgine/models" \
    --fetcher "$hub/linux/scripts/lib/fetch-data-lock.py" --lock "$repo/models/models.lock" \
    --file deim_dfine_n_coco.onnx --file deim_dfine_n_coco.LICENSE --file deim_dfine_n_coco.NOTICE
  sums="$(cd "$prefix" && sha256sum -- "${programs[@]}")"
  [[ "${program_sums:=$sums}" == "$sums" ]] || { echo "The $1 package's demo programs are not the tarball's" >&2; return 1; }
  rm -rf -- "$GPU_PACKAGE_ROOT"
}

verify_package tar "$tarball"
verify_package deb "$deb"
verify_package appimage "$appimage"
echo 'PASS: finished GPU package ORT payloads and locked models match their sources'
