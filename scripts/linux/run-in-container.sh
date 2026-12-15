#!/usr/bin/env bash
# run-in-container.sh <command...>: every local build, test and lint run goes through the CI image, as CI's does.
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=lib/antfrastructure.sh
source "${SCRIPT_DIR}/lib/antfrastructure.sh"
[[ $# -gt 0 ]] || { echo "usage: run-in-container.sh <command...>" >&2; exit 2; }
# Named volumes, not the checkout's name: every clone of this repo shares one Cargo and one sccache disk level.
antfrastructure_exec linux/scripts/run-in-ci-image.sh "${KATAGLYPHIS_REPO_ROOT}" \
  --user 0:0 --env HOME=/tmp/home --env CARGO_HOME=/cargo \
  --volume aa-cargo:/cargo --volume aa-sccache:/var/cache/sccache -- "$@"
