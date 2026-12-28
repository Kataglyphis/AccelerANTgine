#!/usr/bin/env bash
# Checks that the configure refuses an OxidANT whose bridge profile aborts on a panic, or that is not checked out.
set -euo pipefail

# shellcheck source=suite-fixture.sh
source "$(dirname "${BASH_SOURCE[0]}")/suite-fixture.sh"
root=$SUITE_ROOT work=$SUITE_WORK log="${SUITE_WORK}/output"

cat > "${work}/check.cmake" <<'CMAKE'
include("${MODULE}")
accelerantgine_check_bridge_profile("${MANIFEST}")
CMAKE

check() {
  cmake "-DMODULE=${root}/cmake/OxidantBridge.cmake" "-DMANIFEST=$1" -P "${work}/check.cmake"
}

manifest="${root}/third_party/OxidANT/Cargo.toml"
check "${manifest}" >"${log}" 2>&1 || { cat "${log}" >&2; exit 1; }

# Another profile's unwind must not answer for the bridge's.
write_manifest() { printf '[profile.release]\npanic = "%s"\n\n[profile.bridge]\n%s\n\n[profile.last]\npanic = "%s"\n' "$1" "$2" "$1" > "${work}/Cargo.toml"; }
write_manifest abort $'inherits = "release"\npanic = "unwind"'
check "${work}/Cargo.toml" >"${log}" 2>&1 || { cat "${log}" >&2; exit 1; }
write_manifest unwind $'inherits = "release"\npanic = "abort"'
suite_refuses_logged 'an aborting bridge profile was accepted' 'must say panic = "unwind"' "${log}" check "${work}/Cargo.toml"
write_manifest unwind $'inherits = "release"\n# panic = "unwind"'
suite_refuses_logged 'a bridge profile without a panic setting was accepted' 'must say panic = "unwind"' "${log}" check "${work}/Cargo.toml"
printf '[profile.release]\ninherits = "release"\npanic = "unwind"\n' > "${work}/Cargo.toml"
suite_refuses_logged 'a manifest without a bridge profile was accepted' '[profile.bridge]' "${log}" check "${work}/Cargo.toml"
suite_refuses_logged 'a missing submodule was accepted' 'submodule update --init third_party/OxidANT' "${log}" check "${work}/none/Cargo.toml"
echo 'oxidant bridge: all checks passed'
