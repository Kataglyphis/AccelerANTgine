#!/usr/bin/env bash
set -euo pipefail

if [[ $# -ne 3 ]]; then echo 'usage: profile-gpu-candidate.sh ARTIFACT_DIR MODEL DEVICE' >&2; exit 2; fi
artifact_dir=$1 device=$3
model="$(realpath -e "$2")"
case "$device" in cpu|cuda|migraphx) ;; *) echo 'Unsupported profile device' >&2; exit 2 ;; esac
# shellcheck source=lib/detector-evidence.sh
source "$(dirname "${BASH_SOURCE[0]}")/lib/detector-evidence.sh"
repo=$DETECTOR_EVIDENCE_REPO
tarball="$(gpu_package_only 'candidate tarball' "$artifact_dir"/*.tar.gz)"
appimage="$(gpu_package_only 'candidate AppImage' "$artifact_dir"/*.AppImage)"
deb="$(gpu_package_only 'candidate DEB' "$artifact_dir"/*.deb)"
stage="$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/accelerantgine-profile.XXXXXXXX")"
trap 'rm -rf -- "$stage"' EXIT
stage="$(realpath -e "$stage")"
# A check for a receipt keeps its profiles and detections; else they go with the unpacked packages.
evidence="${GPU_EVIDENCE_DIR:-$stage}"
shopt -s nullglob

# Usage: profile_package tar|appimage|deb FILE; the demo and the model must be the package's own.
profile_package() {
  local kind=$1 root demo resolved
  local -a demos models run
  gpu_package_open "$kind" "$2" "$stage"
  root=$GPU_PACKAGE_ROOT
  mapfile -d '' -t demos < <(find "$root" -type f -path '*/usr/bin/AccelerANTgine_demo' -print0)
  [[ ${#demos[@]} -eq 1 && -x ${demos[0]} && ! -L ${demos[0]} ]] || {
    echo "Expected one executable ${kind} demo wrapper" >&2; return 1;
  }
  demo=${demos[0]}
  (detector_evidence_inside "$root" "$demo" "${kind} demo" >/dev/null)
  run=(gpu_package_env --chdir="$stage" GST_REGISTRY_1_0="$stage/$kind-gst-registry.bin"
    timeout "${PROFILE_GPU_TIMEOUT:-2700}" "$demo")
  "${run[@]}" --onnx-only --profile "$evidence/$kind-ort-profile"
  detector_evidence_verify_profile "${kind} ORT" "$device" 0 "$evidence/$kind"-ort-profile*.json
  "${run[@]}" --video-check --model "$model" --device "$device" --profile "$evidence/$kind-video-profile"
  detector_evidence_verify_profile "${kind} video inference ORT" "$device" 0 "$evidence/$kind"-video-profile*.json
  if [[ "$device" != cpu ]]; then
    mapfile -d '' -t models < <(find "$root" -type f -path '*/share/accelerantgine/models/deim_dfine_n_coco.onnx' -print0)
    [[ ${#models[@]} -eq 1 && ! -L ${models[0]} ]] || { echo "Expected one ${kind} packaged model" >&2; return 1; }
    resolved="$(detector_evidence_inside "$root" "${models[0]}" "${kind} model")"
    bash "$repo/scripts/linux/check-gpu-detector-parity.sh" "$demo" "$resolved" "$device" "$evidence/$kind-detector-parity"
  fi
}

profile_package tar "$tarball"
profile_package appimage "$appimage"
profile_package deb "$deb"
