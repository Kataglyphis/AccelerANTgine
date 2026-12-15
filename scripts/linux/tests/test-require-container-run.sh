#!/usr/bin/env bash
# The lane entry scripts refuse a host run; only the marker 1, which run-in-container.sh's runner sets, passes the guard.
set -euo pipefail

# shellcheck source=suite-fixture.sh
source "$(dirname "${BASH_SOURCE[0]}")/suite-fixture.sh"
root=$SUITE_ROOT work=$SUITE_WORK

# The probe sources the real ci-common.sh, passes the guard and says so.
probe="${work}/probe.sh"
printf '#!/usr/bin/env bash\nset -euo pipefail\nsource %q\nrequire_container_run\necho "guard passed"\n' \
  "${root}/scripts/linux/ci-common.sh" > "${probe}"

# run_probe [VAR=VALUE...]: the probe without the fixture's marker, plus the given variables.
run_probe() { (cd "${work}" && env -u KATAGLYPHIS_IN_CONTAINER "$@" bash "${probe}") > "${work}/out" 2>&1; }

suite_expect 2 'a host run without the marker stops with exit 2' run_probe
grep -qF 'bash scripts/linux/run-in-container.sh bash scripts/linux/probe.sh' "${work}/out" \
  || fail 'the refusal does not name the wrapper'
grep -qx 'guard passed' "${work}/out" && fail 'the script went on after the refusal'
suite_expect 2 'a marker other than 1 does not pass' run_probe KATAGLYPHIS_IN_CONTAINER=0
suite_expect 0 'the marker 1 passes' run_probe KATAGLYPHIS_IN_CONTAINER=1
grep -qx 'guard passed' "${work}/out" || fail 'the marked run did not go on'

# A real entry script stops before its lane starts.
suite_expect 2 'ci-init.sh refuses a host run' \
  bash -c 'cd "$1" && env -u KATAGLYPHIS_IN_CONTAINER bash scripts/linux/ci-init.sh > "$2" 2>&1' _ "${root}" "${work}/out"

# Every entry point calls the guard; the wrapper and the lint gates stay host scripts.
for script in "${root}"/scripts/linux/ci-*.sh "${root}/scripts/linux/run-static-analysis-format.sh"; do
  [[ "${script##*/}" != ci-common.sh ]] || continue
  grep -qx 'require_container_run' "${script}" || fail "${script##*/} does not call require_container_run"
done

suite_finish require-container-run
echo 'require-container-run: all cases passed'
