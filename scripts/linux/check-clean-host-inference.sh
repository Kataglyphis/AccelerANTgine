#!/usr/bin/env bash
# Run the locked model with each packaged runtime loader on a clean host.
set -euo pipefail

if [[ $# -lt 2 || $# -gt 3 ]]; then
  echo 'usage: check-clean-host-inference.sh --demo EXECUTABLE [MODEL] | --appimage APPIMAGE [MODEL]' >&2
  exit 2
fi
kind=$1 target=$2 model=${3:-}
# shellcheck source=/dev/null
source "$(dirname "${BASH_SOURCE[0]}")/../../third_party/ANTfrastructure/linux/scripts/lib/gpu-profile-env.sh"
work="$(mktemp -d "${RUNNER_TEMP:-${TMPDIR:-/tmp}}/accelerantgine-cpu-check.XXXXXXXX")"
trap 'rm -rf -- "$work"' EXIT
case "$kind" in
  --demo) demo=$target ;;
  --appimage)
    target="$(realpath "$target")"
    (cd "$work" && "$target" --appimage-extract >/dev/null)
    demo="$work/squashfs-root/usr/bin/AccelerANTgine_demo"
    ;;
  *) echo 'Expected --demo or --appimage' >&2; exit 2 ;;
esac
[[ -x "$demo" ]] || { echo 'Packaged demo is missing' >&2; exit 1; }
demo="$(realpath -e "$demo")"
model_args=()
if [[ -n "$model" ]]; then
  [[ -r "$model" ]] || { echo 'Requested model is missing' >&2; exit 1; }
  model_args=(--model "$(realpath -e "$model")")
fi
private="$(dirname "$(realpath "$demo")")/../lib/accelerantgine"
libav="$private/gstreamer-1.0/libgstlibav.so"
[[ -f "$libav" ]] || { echo 'Packaged GStreamer libav plugin is missing' >&2; exit 1; }
[[ -f "$private/gstreamer-1.0/libgstjpeg.so" ]] || { echo 'Packaged GStreamer JPEG plugin is missing' >&2; exit 1; }
if ! env LD_LIBRARY_PATH="$private" ldd "$libav" >"$work/libav.log" 2>&1 || grep -q 'not found' "$work/libav.log"; then
  cat "$work/libav.log" >&2
  echo 'GStreamer libav dependencies did not resolve' >&2
  exit 1
fi
# A GPU package's plugin module, with the device and the provider name that need it.
plugin=
for row in migraphx:MIGraphX:libmigraphx-ep.so cuda:CUDAExecutionProvider:libonnxruntime_providers_cuda.so; do
  [[ -f "$private/${row##*:}" ]] || continue
  IFS=: read -r device provider plugin <<<"$row"
  plugin="$(realpath -e "$private/$plugin")"
done
for mode in host bundled; do
  # No setting of the host: a set plugin root, for one, is looked in first, and this check is of the package's own module.
  args=(gpu_package_env -u LD_LIBRARY_PATH)
  if [[ "$mode" == bundled ]]; then args+=(KATAGLYPHIS_BUNDLED_GLIBC=1); fi
  if ! (cd "$work" && "${args[@]}" "$demo" --onnx-only "${model_args[@]}" --device cpu) >"$work/$mode.log" 2>&1; then
    cat "$work/$mode.log" >&2
    exit 1
  fi
  if ! grep -Fq 'Output 0 shape: [1, 300, 6] (1800 elements)' "$work/$mode.log"; then
    cat "$work/$mode.log" >&2
    echo "Unexpected output from the $mode runtime" >&2
    exit 1
  fi
  if ! (cd "$work" && "${args[@]}" GST_PLUGIN_PATH_1_0="$work/outside-plugins" "$demo" --video-check "${model_args[@]}" --device cpu) >"$work/$mode-video.log" 2>&1; then
    cat "$work/$mode-video.log" >&2
    exit 1
  fi
  if ! grep -Fq 'GStreamer video frame inference passed' "$work/$mode-video.log"; then
    cat "$work/$mode-video.log" >&2
    echo "The $mode runtime did not complete video frame inference" >&2
    exit 1
  fi
  echo "$mode runtime: locked-model CPU inference passed"
  [[ -n "$plugin" ]] || continue
  # A clean host has no GPU runtime: the named device must fail on the packaged module and never run on the CPU.
  if (cd "$work" && "${args[@]}" "$demo" --onnx-only "${model_args[@]}" --device "$device") >"$work/$mode-gpu.log" 2>&1 ||
    ! grep -Fq "$provider failed to register: $plugin: " "$work/$mode-gpu.log"; then
    cat "$work/$mode-gpu.log" >&2
    echo "The $mode runtime did not refuse $device on its packaged plugin module" >&2
    exit 1
  fi
  echo "$mode runtime: $device was refused on the packaged plugin module"
done
