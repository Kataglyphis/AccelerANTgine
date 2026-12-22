#!/usr/bin/env bash
# Shared inputs and legs of the detector checks; callers keep their own usage, comparisons and verdicts.

DETECTOR_EVIDENCE_REPO=$(cd "$(dirname "${BASH_SOURCE[0]}")/../../.." && pwd)
DETECTOR_EVIDENCE_SHARED="$DETECTOR_EVIDENCE_REPO/third_party/ANTfrastructure/shared/python"
# shellcheck source=/dev/null
source "$DETECTOR_EVIDENCE_REPO/third_party/ANTfrastructure/linux/scripts/lib/gpu-profile-env.sh"

# Usage: detector_evidence_args WANT USAGE DEMO MODEL [MORE...]; a wrong count exits 2 before any path is resolved.
detector_evidence_args() {
  local want=$1 usage=$2
  shift 2
  if [[ $# -ne $want ]]; then echo "usage: $usage" >&2; exit 2; fi
  DETECTOR_DEMO=$(realpath -e "$1")
  DETECTOR_MODEL=$(realpath -e "$2")
}

# Usage: detector_evidence_prepare MISSING_MESSAGE FIXTURE NEW_EVIDENCE_DIR; proves every input before creating the directory.
detector_evidence_prepare() {
  local repo=$DETECTOR_EVIDENCE_REPO missing_message=$1 parity_help profile_help
  _detector_fixture=$2
  [[ -x "$DETECTOR_DEMO" && -f "$DETECTOR_MODEL" && -f "$_detector_fixture" && -f "$DETECTOR_EVIDENCE_SHARED/verify_ort_profile.py" && -f "$DETECTOR_EVIDENCE_SHARED/compare_detector_parity.py" ]] || {
    echo "$missing_message" >&2; exit 1;
  }
  parity_help=$(python3 -I "$DETECTOR_EVIDENCE_SHARED/compare_detector_parity.py" --help)
  profile_help=$(python3 -I "$DETECTOR_EVIDENCE_SHARED/verify_ort_profile.py" --help)
  [[ "$parity_help" == *--pairwise* && "$profile_help" == *--min-runs* ]] || {
    echo 'Pinned shared helpers lack pairwise or per-run verification' >&2; exit 1;
  }
  local -a locked_hashes
  mapfile -t locked_hashes < <(awk '$2 == "deim_dfine_n_coco.onnx" {print $1}' "$repo/models/models.lock")
  [[ ${#locked_hashes[@]} -eq 1 && ${locked_hashes[0]} =~ ^[a-f0-9]{64}$ ]] || { echo 'Invalid model lock' >&2; exit 1; }
  printf '%s  %s\n' "${locked_hashes[0]}" "$DETECTOR_MODEL" | sha256sum -c -
  printf '%s  %s\n' '6d375ac20fadfd400b3033084f8b0581dcc145f7c14e3b24b97975e379c52999' "$_detector_fixture" | sha256sum -c -
  mkdir -- "$3"
  DETECTOR_EVIDENCE_DIR=$(realpath -e "$3")
  _detector_fixture=$(realpath -e "$_detector_fixture")
}

# Usage: detector_evidence_verify_profile LABEL DEVICE MIN_RUNS PROFILES...; MIN_RUNS 0 leaves the verifier's own default.
detector_evidence_verify_profile() {
  local label=$1 device=$2 min_runs=$3
  shift 3
  [[ $# -eq 1 ]] || { echo "Expected one $label profile" >&2; exit 1; }
  local -a runs=()
  [[ "$min_runs" == 0 ]] || runs=(--min-runs "$min_runs")
  python3 -I "$DETECTOR_EVIDENCE_SHARED/verify_ort_profile.py" "$1" --device "$device" "${runs[@]}"
}

# Usage: detector_evidence_inside ROOT PATH LABEL; prints the resolved PATH, or refuses one that escapes ROOT.
detector_evidence_inside() {
  local resolved
  resolved="$(realpath -e "$2")"
  case "$resolved" in "$1"/*) ;; *) echo "$3 escapes its package" >&2; exit 1 ;; esac
  printf '%s\n' "$resolved"
}

# Usage: detector_evidence_leg LABEL DEVICE OUTPUT REPEAT [WRAPPER...] -- [ENV_ARGUMENT...]; the demo runs twice in one session and both profiled runs are proved.
detector_evidence_leg() {
  local label=$1 device=$2 output=$3 repeat=$4 evidence=$DETECTOR_EVIDENCE_DIR
  local -a wrapper=()
  shift 4
  while [[ $1 != -- ]]; do wrapper+=("$1"); shift; done
  shift
  gpu_package_env "$@" GST_REGISTRY_1_0="$evidence/$label-gst-registry.bin" "${wrapper[@]}" "$DETECTOR_DEMO" --model "$DETECTOR_MODEL" --device "$device" \
    --detector-image "$_detector_fixture" --detector-output "$evidence/$output.json" \
    --detector-repeat-output "$evidence/$repeat.json" --profile "$evidence/$label-profile"
  shopt -s nullglob
  detector_evidence_verify_profile "$label detector" "$device" 2 "$evidence/$label-profile/"*.json
}

# Usage: detector_evidence_compare [--pairwise] RESULT...; evidence basenames, the first one the CPU baseline unless --pairwise.
detector_evidence_compare() {
  local -a options=() results=()
  if [[ $1 == --pairwise ]]; then options=(--pairwise); shift; fi
  results=("${@/#/"$DETECTOR_EVIDENCE_DIR/"}")
  python3 -I "$DETECTOR_EVIDENCE_SHARED/compare_detector_parity.py" "${options[@]}" "${results[@]/%/.json}"
}
