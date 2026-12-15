#!/usr/bin/env bash
# ci-profile-bench.sh - perf over the CLI and the Google Benchmark suite, built with ANTfrastructure's cmake-build.sh.
set -euo pipefail

_SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck disable=SC1091
source "${_SCRIPT_DIR}/ci-common.sh"
require_container_run
# shellcheck source=scripts/linux/lib/signalling.sh
source "${_SCRIPT_DIR}/lib/signalling.sh"

# antfrastructure_path (via ci-common.sh) honours the ANTFRASTRUCTURE_DIR override; the directive lets shellcheck see the knobs read there.
# shellcheck source=third_party/ANTfrastructure/linux/scripts/lib/cmake-build.sh
source "$(antfrastructure_path linux/scripts/lib/cmake-build.sh)"

PERF_TIMEOUT_SECONDS="180"
# The window the workload still runs for when perf cannot (see perf_probe).
SMOKE_SECONDS="10"
# Where this script's own signalling server listens (see start_signalling_server).
SIGNALLING_PORT="18443"
BUILD_DIR="build"
COMPILER="clang"
GCC_PROFILE_PRESET="linux-profile-GNU"
CLANG_PROFILE_PRESET="linux-profile-clang"
LOGS_DIR="logs"
PROFILE_OUTPUT=""

PROFILE_BINARY="bin/AccelerANTgine"

# Without --webrtc the CLI only prints its version; the headless test source streams until stopped.
PROFILE_ARGS="--webrtc --source test"

ci_parse_value_options profile-bench "$@"

# Deliberate word-splitting: --profile-args is a whole argv tail, not a single token.
read -r -a PROFILE_ARGS_ARR <<<"${PROFILE_ARGS}"

WORKSPACE_DIR="$(pwd)"
PROFILE_OUTPUT="${WORKSPACE_DIR}/${LOGS_DIR}/profile.prof"
mkdir -p "${WORKSPACE_DIR}/${LOGS_DIR}"

if [[ "${COMPILER}" == "gcc" ]]; then
  PRESET="${GCC_PROFILE_PRESET}"
else
  PRESET="${CLANG_PROFILE_PRESET}"
fi

CMAKE_BUILD_SAFE_DIRECTORY="${WORKSPACE_DIR}"

info "Using profiling preset: ${PRESET}"
# About 2 GB per TU; the 4000 MB default would cut the job count on memory-capped runners.
cmake_build_main --preset "${PRESET}" --build-dir "${BUILD_DIR}" --clean-build-dir true --mb-per-job 2000

if [[ ! -x "${BUILD_DIR}/${PROFILE_BINARY}" ]]; then
  die "Profiling target '${BUILD_DIR}/${PROFILE_BINARY}' is missing or not executable after building preset '${PRESET}'."
fi

# Shared by the probe and the real run, so a passing probe vouches for exactly these options.
PERF_RECORD_ARGS=(-F 99 --call-graph dwarf)

# gperftools' default libgcc walker segfaulted 6 of 140 arm64 starts at 4 kHz in its SIGPROF handler; generic_fp 0 of 210.
STACK_WALKER="${TCMALLOC_STACKTRACE_METHOD:-}"
if [[ -z "${STACK_WALKER}" && "$(uname -m)" == "aarch64" ]]; then
  STACK_WALKER="generic_fp"
fi

# Sets PERF_SKIP_REASON when this host cannot run perf, as on a CI runner (docs/source/engineering_notes.md, Profiling).
perf_probe() {
  PERF_SKIP_REASON=""
  if ! command -v perf >/dev/null 2>&1; then
    PERF_SKIP_REASON="no 'perf' on PATH"
    return 0
  fi
  local probe_dir probe_out probe_status=0
  probe_dir="$(mktemp -d)"
  probe_out="$(timeout 60 perf record "${PERF_RECORD_ARGS[@]}" -o "${probe_dir}/probe.data" -- true 2>&1)" \
    || probe_status=$?
  rm -rf "${probe_dir}"
  if [[ "${probe_status}" -ne 0 ]]; then
    PERF_SKIP_REASON="'perf record ${PERF_RECORD_ARGS[*]} -- true' exited ${probe_status}: ${probe_out//$'\n'/ | }"
  fi
}

# With no signalling server the CLI fails about 200 ms in; not 8443, a dev box's own port (docs/source/engineering_notes.md, Profiling).
SIGNALLING_PID=""
WORKLOAD_ARGS=("${PROFILE_ARGS_ARR[@]}")

workload_needs_signalling_server() {
  local arg webrtc=1
  for arg in "${PROFILE_ARGS_ARR[@]}"; do
    case "${arg}" in
      --server | --server=* | -server | -server=*) return 1 ;;
      --webrtc | --webrtc=true | -webrtc | -webrtc=true) webrtc=0 ;;
    esac
  done
  return "${webrtc}"
}

start_signalling_server() {
  workload_needs_signalling_server || return 0
  command -v gst-webrtc-signalling-server >/dev/null 2>&1 \
    || die "The workload needs a WebRTC signalling server and there is no gst-webrtc-signalling-server on PATH (gst-plugins-rs; the CI image has it in /opt/gstreamer/bin). Install it, or name a running server with --profile-args '... --server ws://HOST:PORT'."
  local log="${WORKSPACE_DIR}/${LOGS_DIR}/signalling-server.log"
  trap stop_signalling_server EXIT
  start_local_signalling "${SIGNALLING_PORT}" "${log}" SIGNALLING_PID \
    || die "no signalling server on 127.0.0.1:${SIGNALLING_PORT} (port taken? --signalling-port picks another): $(tail -n 3 "${log}" | tr '\n' ' ')"
  WORKLOAD_ARGS+=("--server=ws://127.0.0.1:${SIGNALLING_PORT}")
  info "signalling server for the workload: ws://127.0.0.1:${SIGNALLING_PORT} (log: ${log})"
}

stop_signalling_server() {
  [[ -n "${SIGNALLING_PID}" ]] || return 0
  stop_local_signalling "${SIGNALLING_PID}"
  SIGNALLING_PID=""
  trap - EXIT
}

# capture_crash <what> <status> <argv...>: a signal death's status, core and the backtrace of argv rerun, for the workflow's upload.
capture_crash() {
  local what="$1" status="$2" dir core
  shift 2
  dir="${BUILD_DIR}/crash-evidence"
  mkdir -p "${dir}"
  printf '%s: exit %s, signal %s\n' "${what}" "${status}" "$((status - 128))" >"${dir}/status.txt"
  shopt -s nullglob
  for core in "${BUILD_DIR}"/core*; do
    [[ -f "${core}" ]] && mv "${core}" "${dir}/"
  done
  shopt -u nullglob
  if command -v gdb >/dev/null 2>&1; then
    (cd "${BUILD_DIR}" && timeout 240 gdb -batch -ex run -ex 'thread apply all bt 40' \
      --args "$@") >"${dir}/backtrace.txt" 2>&1 || true
    grep -q '^Thread ' "${dir}/backtrace.txt" \
      || echo "the rerun did not crash within 240 s: no backtrace (a core, if any, is in this directory)" >>"${dir}/backtrace.txt"
  else
    echo "gdb is not on PATH: no backtrace" >"${dir}/backtrace.txt"
  fi
  info "crash evidence in ${dir}"
}

# run_workload <what> <window-seconds> [recorder argv...] - timeout's 124 is the expected end; an early 0 profiled nothing.
run_workload() {
  local what="$1" window="$2" status=0
  shift 2
  start_signalling_server
  (
    ulimit -c unlimited 2>/dev/null || true
    cd "${BUILD_DIR}" && timeout "${window}" \
      "$@" env CPUPROFILE="${PROFILE_OUTPUT}" ${STACK_WALKER:+"TCMALLOC_STACKTRACE_METHOD=${STACK_WALKER}"} \
      "./${PROFILE_BINARY}" "${WORKLOAD_ARGS[@]}"
  ) || status=$?
  stop_signalling_server

  if [[ "${status}" -eq 124 ]]; then
    info "${what} window closed by the configured ${window}s timeout (the intended bound)"
  elif [[ "${status}" -eq 0 ]]; then
    die "profiled workload exited cleanly before the ${window}s window closed - under '${PROFILE_ARGS}' the CLI streams until stopped, so an early exit 0 means nothing was profiled"
  elif [[ "${status}" -gt 128 ]]; then
    capture_crash "${what}" "${status}" "./${PROFILE_BINARY}" "${WORKLOAD_ARGS[@]}"
    die "${what} died on signal $((status - 128)) (exit ${status}); its evidence is in ${BUILD_DIR}/crash-evidence"
  else
    die "${what} failed with exit code ${status}"
  fi
}

perf_probe
if [[ -z "${PERF_SKIP_REASON}" ]]; then
  run_workload "perf record" "${PERF_TIMEOUT_SECONDS}" perf record "${PERF_RECORD_ARGS[@]}" --
  info "perf data: ${BUILD_DIR}/perf.data"
else
  warn "perf record SKIPPED - this host cannot run perf: ${PERF_SKIP_REASON}"
  warn "No perf.data is written. perf needs the 'perf' binary (Ubuntu 26.04: package linux-perf) and permission to open perf events (CAP_PERFMON or --privileged in a container, or a low enough kernel.perf_event_paranoid). The workload still runs for ${SMOKE_SECONDS}s without a recorder, so one that stops streaming early fails here either way."
  run_workload "workload (no recorder)" "${SMOKE_SECONDS}"
fi

if [[ -s "${PROFILE_OUTPUT}" ]]; then
  info "gperftools CPU profile: ${PROFILE_OUTPUT} (stack walker: ${STACK_WALKER:-the gperftools default})"
else
  # Expected without libprofiler: the build falls back to -pg and CPUPROFILE is inert.
  info "no gperftools profile at ${PROFILE_OUTPUT} (libprofiler not linked; ProjectOptions.cmake fell back to -pg)"
fi

# The detector benchmarks read the lock-verified model; KATAGLYPHIS_REQUIRE_MODEL=1 fails a run that cannot load it.
model_fetcher="$(antfrastructure_path linux/scripts/lib/fetch-data-lock.py)"
python3 -I "${model_fetcher}" --lock "${WORKSPACE_DIR}/models/models.lock"
PERF_DIR="${WORKSPACE_DIR}/${LOGS_DIR}/perf"
mkdir -p "${PERF_DIR}"
PERF_ARGS=(--benchmark_out="${PERF_DIR}/results.json" --benchmark_out_format=json)
perf_status=0
# Inside capture_crash's reach, as the profiled workloads are: a signal death keeps its core and a backtrace.
(cd "${BUILD_DIR}" || exit 1; ulimit -c unlimited 2>/dev/null || true; KATAGLYPHIS_REQUIRE_MODEL=1 ./perfTestSuite "${PERF_ARGS[@]}") || perf_status=$?
if [[ "${perf_status}" -gt 128 ]]; then
  capture_crash perfTestSuite "${perf_status}" ./perfTestSuite "${PERF_ARGS[@]}"
  die "perfTestSuite died on signal $((perf_status - 128)) (exit ${perf_status}); its evidence is in ${BUILD_DIR}/crash-evidence"
elif [[ "${perf_status}" -ne 0 ]]; then
  die "perfTestSuite failed with exit code ${perf_status}"
fi

# Instruction counts at one ORT thread; a key with a recorded baseline gates (AGENTS.md section 5).
case "$(uname -m)" in x86_64) PERF_ARCH=x64 ;; aarch64) PERF_ARCH=arm64 ;; *) PERF_ARCH="$(uname -m)" ;; esac
# Both hosted arches have recorded baselines, so a missing entry there is a broken gate, not a first run.
PERF_REQUIRE=()
if [[ "${PERF_ARCH}" == x64 || "${PERF_ARCH}" == arm64 ]]; then
  PERF_REQUIRE=(--require-baseline)
fi
KATAGLYPHIS_REQUIRE_MODEL=1 python3 "${_SCRIPT_DIR}/perf-cachegrind.py" --suite "${BUILD_DIR}/perfTestSuite" \
  --key "${PERF_ARCH}-${COMPILER}" --baseline "${WORKSPACE_DIR}/perf/cachegrind-baseline.json" \
  --record "${PERF_DIR}/cachegrind.json" "${PERF_REQUIRE[@]}"
