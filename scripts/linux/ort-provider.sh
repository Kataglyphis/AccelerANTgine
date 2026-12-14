#!/usr/bin/env bash

# Adapted from the hub's linux/scripts/06-packaging/ort-provider.sh (d98a64d); the hub's copy replaces it once pinned.

# Only cpu and migraphx: the rocm image has no GPU core, and CUDA still loads through the in-tree provider (BACKLOG).

# The chain CPU core that the image ships and the demo links.
ort_provider_cpu_lib() { printf '%s/lib' "${ORT_PROVIDER_CPU_ROOT:-/usr/local/lib/onnxruntime-cpu}"; }

# LD_LIBRARY_PATH with CORE first, so the loader finds it before OpenCV's ORT, without a stale chain CPU entry.
ort_provider_ld_path() {
  local core="$1" entry out="$1" cpu
  local -a parts=()
  cpu="$(ort_provider_cpu_lib)"
  IFS=: read -r -a parts <<< "${LD_LIBRARY_PATH:-}"
  for entry in "${parts[@]}"; do
    case "${entry}" in ""|"${cpu}"|"${core}") continue ;; esac
    out="${out}:${entry}"
  done
  printf '%s' "${out}"
}

# Points the loader and ORT's variables at the chain core; a migraphx request never falls back to the CPU.
ort_select_provider() {
  local provider="${1:-}" core plugin="" need
  case "${provider}" in
    cpu) core="$(ort_provider_cpu_lib)" ;;
    migraphx)
      core="$(ort_provider_cpu_lib)"
      plugin="${ORT_AMDGPU_EP_ROOT:-/usr/local/lib/onnxruntime-ep-amdgpu}"
      ;;
    *) printf 'ort_select_provider: provider "%s" is not one of cpu, migraphx\n' "${provider}" >&2; return 2 ;;
  esac
  for need in "${core}/libonnxruntime.so" "${core}/libonnxruntime.so.1"; do
    if [ ! -f "${need}" ]; then
      printf 'ort_select_provider: %s needs %s, which this image does not have\n' "${provider}" "${need}" >&2
      return 3
    fi
  done
  if [ "${provider}" = migraphx ] && [ ! -f "${plugin}/lib/libmigraphx-ep.so" ]; then
    printf 'ort_select_provider: migraphx needs %s/lib/libmigraphx-ep.so, which this image does not have\n' \
      "${plugin}" >&2
    return 3
  fi
  export ORT_LIB_LOCATION="${core}" ORT_DYLIB_PATH="${core}/libonnxruntime.so"
  export ORT_PREFER_DYNAMIC_LINK=1 ORT_SKIP_DOWNLOAD=1
  # An empty ORT_LIB_PATH still outranks ORT_LIB_LOCATION in ort-sys, so it is removed, not emptied.
  unset ORT_LIB_PATH
  LD_LIBRARY_PATH="$(ort_provider_ld_path "${core}")"
  export LD_LIBRARY_PATH
  if [ "${provider}" = migraphx ]; then export ORT_AMDGPU_EP_ROOT="${plugin}"; fi
  return 0
}
