#!/usr/bin/env bash
# Every lane entry script refuses a host run; the hub tests the guard itself.
set -uo pipefail
scripts="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
# shellcheck source=scripts/linux/lib/antfrastructure.sh
source "${scripts}/lib/antfrastructure.sh"
antfrastructure_source linux/scripts/lib/test-harness.sh || exit 1

t_case 'every lane entry script refuses a host run'
for script in "${scripts}"/ci-*.sh "${scripts}/run-static-analysis-format.sh"; do
  # The one library among them.
  [[ "${script##*/}" == ci-common.sh ]] || t_assert_container_only "${script}"
done

t_summary
