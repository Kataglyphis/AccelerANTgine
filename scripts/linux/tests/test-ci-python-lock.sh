#!/usr/bin/env bash
# This tests wheel-driver sequencing and the stub drift verdict, not native compilation or other wheel contents.
set -euo pipefail
# shellcheck source=suite-fixture.sh
source "$(dirname "${BASH_SOURCE[0]}")/suite-fixture.sh"
repo=$SUITE_ROOT tmp=$SUITE_WORK
workspace=$(suite_new_workspace)
mkdir -p "${workspace}/hub/linux/scripts/02-toolchain/python"
cp "${repo}/scripts/linux/ci-python-bindings.sh" "${repo}/scripts/linux/check-python-stub.py" "${workspace}/scripts/linux/"
mkdir -p "${workspace}/Bindings/python/kataglyphis_inference"
printf 'HAS_ONNXRUNTIME: bool = True\n' > "${workspace}/Bindings/python/kataglyphis_inference/_core.pyi"
cp "${workspace}/Bindings/python/kataglyphis_inference/_core.pyi" "${tmp}/built.pyi"
touch "${workspace}/hub/linux/scripts/02-toolchain/python/free-threaded-wheel.py"
suite_log_stubs > "${workspace}/scripts/linux/ci-common.sh"
cat >> "${workspace}/scripts/linux/ci-common.sh" <<'STUB'
ci_parse_value_options() {
  shift
  while (($#)); do
    case "$1" in
      --workspace-dir) WORKSPACE_DIR="$2" ;;
      --build-root) BUILD_ROOT="$2" ;;
      --out-dir) OUT_DIR="$2" ;;
      *) return 1 ;;
    esac
    shift 2
  done
}
ci_fetch_llm_model() { printf '%s/resources/models/smollm2_135m_instruct-cpu\n' "$1"; }
STUB
cat > "${workspace}/bin/uv" <<'STUB'
#!/usr/bin/env bash
set -euo pipefail
if [[ "$1" == python ]]; then printf '/fake/%s\n' "$4"; exit; fi
printf 'uv %s\n' "$*" >> "${UV_TEST_LOG}"
case "$1" in
  build)
    out='' python=''
    while (($#)); do
      case "$1" in --out-dir) out="$2";; --python) python="$2";; esac
      shift
    done
    abi=cp314; [[ "$python" != *t ]] || abi=cp314t
    mkdir -p "$out"
    python3 -I -c 'import sys, zipfile; zipfile.ZipFile(sys.argv[1], "w").write(sys.argv[2], "kataglyphis_inference/_core.pyi")' \
      "$out/kataglyphis_inference-0.0.3-cp314-${abi}-linux_x86_64.whl" "${UV_TEST_STUB}"
    ;;
  venv)
    venv="${@: -1}"
    mkdir -p "$venv/bin"
    cat > "$venv/bin/python" <<'SHELL_STUB'
#!/usr/bin/env bash
printf 'python %s\n' "$*" >> "${UV_TEST_LOG}"
SHELL_STUB
    chmod +x "$venv/bin/python"
    ;;
  export)
    [[ "${UV_TEST_FAIL_EXPORT}" == 0 ]] || exit 23
    while (($#)); do
      if [[ "$1" == --output-file ]]; then touch "$2"; break; fi
      shift
    done
    ;;
esac
STUB
chmod +x "${workspace}/bin/uv"
export PATH="${workspace}/bin:${PATH}" ANTFRASTRUCTURE_DIR="${workspace}/hub" PYTHON_MAJOR_MINOR=3.14
export UV_TEST_LOG="${tmp}/calls" UV_TEST_FAIL_EXPORT=0 UV_TEST_STUB="${tmp}/built.pyi"
cd "${workspace}"
args=(--workspace-dir "${workspace}" --build-root "${tmp}/build root" --out-dir 'dist wheels')
bash scripts/linux/ci-python-bindings.sh "${args[@]}"
mapfile -t calls < "${UV_TEST_LOG}"
[[ ${#calls[@]} -eq 15 ]] || { printf 'expected both wheel lifecycles\n' >&2; exit 1; }
[[ "${calls[0]}" == 'uv build '* && "${calls[2]}" == *' --no-deps '*cp314-linux* &&
   "${calls[3]}" == 'uv export '* && "${calls[4]}" == *' --no-deps -r '* &&
   "${calls[5]}" == 'python -m pytest '* && "${calls[6]}" == 'python -m pytest '*contract_text_generation.py* &&
   "${calls[7]}" == 'uv build '* &&
   "${calls[9]}" == *' --no-deps '*cp314t-linux* && "${calls[10]}" == 'python -I '* &&
   "${calls[11]}" == 'uv export '* && "${calls[12]}" == *' --no-deps -r '* &&
   "${calls[13]}" == 'python -m pytest '* && "${calls[14]}" == 'python -m pytest '*contract_text_generation.py* ]] ||
  { printf 'wheel lifecycle changed\n' >&2; exit 1; }
[[ "${calls[0]}" == *' -C cmake.define.COMPILER_CACHE=sccache '* && "${calls[7]}" == *' -C cmake.define.COMPILER_CACHE=sccache '* ]] ||
  { printf 'a wheel build bypassed sccache\n' >&2; exit 1; }
[[ "${calls[5]}" != *contract_text_generation.py* ]] || { printf 'the contract joined the model-free run\n' >&2; exit 1; }
: > "${UV_TEST_LOG}"
export UV_TEST_FAIL_EXPORT=1
if bash scripts/linux/ci-python-bindings.sh "${args[@]}"; then
  printf 'failed lock export was accepted\n' >&2; exit 1
fi
[[ "$(< "${UV_TEST_LOG}")" != *'python -m pytest '* ]] || { printf 'tests ran after failed lock export\n' >&2; exit 1; }
: > "${UV_TEST_LOG}"
export UV_TEST_FAIL_EXPORT=0
printf 'HAS_ONNXRUNTIME: bool = False\n' > "${tmp}/built.pyi"
if bash scripts/linux/ci-python-bindings.sh "${args[@]}"; then
  printf 'a drifted stub was accepted\n' >&2; exit 1
fi
[[ "$(< "${UV_TEST_LOG}")" != *'uv venv '* ]] || { printf 'the wheel was installed after stub drift\n' >&2; exit 1; }
printf 'wheel lock lifecycle passed for GIL and free-threaded ABIs\n'
