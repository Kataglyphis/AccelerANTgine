#!/usr/bin/env bash

# Runs the demo on AMD's plugin MIGraphX EP in the rocm image and counts the placement (CON231 step 2).

# Run inside :latest-rocm with --device /dev/kfd --device /dev/dri; the image's module loads, nothing falls back.
set -euo pipefail

if [[ $# -ne 3 ]]; then echo 'usage: check-migraphx-plugin-image.sh DEMO MODEL OUT_DIR' >&2; exit 2; fi
repo="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)"
demo="$(realpath -e "$1")"
model="$(realpath -e "$2")"
out="$3"
mkdir -- "$out"
export PYTHONDONTWRITEBYTECODE=1

# shellcheck source=ort-provider.sh
source "${repo}/scripts/linux/ort-provider.sh"
ort_select_provider migraphx

if ! "$demo" --video-check --model "$model" --device migraphx --profile "$out/migraphx-profile" \
  > "$out/migraphx-run.log" 2>&1; then
  tail -n 40 "$out/migraphx-run.log" >&2
  echo 'The MIGraphX demo run failed' >&2
  exit 1
fi
shopt -s nullglob
profiles=("$out"/migraphx-profile*.json)
[[ ${#profiles[@]} -eq 1 ]] || { echo 'Expected one MIGraphX profile' >&2; exit 1; }
python3 -I "${repo}/third_party/ANTfrastructure/shared/python/verify_ort_profile.py" "${profiles[0]}" --device migraphx

for which in migraphx cpu; do
  python3 -I "${repo}/scripts/linux/migraphx_placement.py" "$model" "$which" 2> "$out/placement-$which.log"
  placed="$(grep -oE '(All nodes|Node\(s\)) placed on \[[A-Za-z0-9_]+\]\. Number of nodes: [0-9]+' \
    "$out/placement-$which.log" | paste -sd ';' - || true)"
  [[ -n "$placed" ]] || { echo "No placement line in the $which session" >&2; exit 1; }
  echo "placement ($which session): $placed"
done
echo 'MIGraphX plugin check passed'
