#!/usr/bin/env bash
# The browser demo's inputs and its two publications; the demo itself is checked in Chrome by web-demo-site.sh.
set -euo pipefail

# shellcheck source=suite-fixture.sh
source "$(dirname "${BASH_SOURCE[0]}")/suite-fixture.sh"
root=$SUITE_ROOT work=$SUITE_WORK

# Usage: demo_data CONFIG; about.json and the license page of a small app.
demo_data() {
  mkdir -p "${work}/app/licenses" "${work}/app/ort/1.0.0-ab"
  touch "${work}/app/ort/1.0.0-ab/ThirdPartyNotices.txt" "${work}/app/app.mjs"
  python3 -I "${root}/scripts/linux/web_demo_data.py" --app "${work}/app" --config "$1" \
    --channel develop --version 1.2.3 --commit abc123 > "${work}/out" 2>&1
}

# The page must run the model with exactly what the native CLI's config says.
settings_agree() {
  demo_data "${root}/resources/configs/inference_config.toml" || return 1
  python3 -I - "${work}/app/about.json" "${root}/resources/configs/inference_config.toml" > "${work}/out" 2>&1 <<'PY'
import json
import sys
import tomllib

with open(sys.argv[1], encoding="utf-8") as handle:
    detector = json.load(handle)["detector"]
with open(sys.argv[2], "rb") as handle:
    model = tomllib.load(handle)["model"]
wanted = {key: model[key] for key in ("input_width", "input_height", "confidence_threshold", "iou_threshold", "output_layout")}
sys.exit(0 if detector == wanted else f"{detector} is not {wanted}")
PY
}
suite_expect pass "the page's settings are the CLI config's" settings_agree

printf '[model]\ninput_width = 640\ninput_height = 640\nconfidence_threshold = 0.25\niou_threshold = 0.45\n' > "${work}/short.toml"
suite_expect fail 'a config without an output layout stops the build' demo_data "${work}/short.toml"

names_the_notices() { grep -Fq 'href="../ort/1.0.0-ab/ThirdPartyNotices.txt"' "${work}/app/licenses/index.html"; }
suite_expect pass 'the license page links a text the site ships' names_the_notices

workspace=$(suite_new_workspace)
cp "${root}/scripts/linux/web-demo-site.sh" "${workspace}/scripts/linux/"
suite_log_stubs > "${workspace}/scripts/linux/ci-common.sh"
# The stubbed cargo stands for the first step after the checks of the arguments: 9 says it was reached.
printf '#!/usr/bin/env bash\nexit 9\n' > "${workspace}/bin/cargo"
chmod +x "${workspace}/bin/cargo"
export KATAGLYPHIS_REPO_ROOT="${workspace}"
site() { PATH="${workspace}/bin:${PATH}" bash "${workspace}/scripts/linux/web-demo-site.sh" "$@" > "${work}/out" 2>&1; }
mkdir -p "${work}/old"
touch "${work}/old/index.html"
suite_expect 1 'a folder with files in it is refused before any step' site stable "${work}/old"
suite_expect 1 'a channel that is neither stable nor develop is refused' site main "${work}/new"
suite_expect 9 'an empty folder goes on to the first step' site stable "${work}/new"

# Usage: job WORKFLOW NAME; that job's lines.
job() { sed -n "/^  $2:\$/,/^  [a-z]/p" "${root}/.github/workflows/$1"; }
# Usage: publishes WORKFLOW JOB CHANNEL; the job builds that channel into the directory of its own name.
publishes() {
  local line text
  text=$(job "$1" "$2")
  printf '%s\n' "${text}" > "${work}/out"
  for line in "command: bash scripts/linux/web-demo-site.sh $3 build-web/$3" "site-dir: build-web/$3" "server-dir: $3" \
    "site-name: $3-demo" 'isolated-apps: app'; do
    grep -Fqx "      ${line}" <<< "${text}" || { echo "no ${line}" >> "${work}/out"; return 1; }
  done
}
suite_expect pass 'develop publishes the develop demo' publishes web-demo.yml develop-demo develop
suite_expect pass 'a release publishes the stable demo' publishes release.yml stable-demo stable
only_main() { grep -Fq "github.ref == 'refs/heads/main' && !inputs.dry-run" <<< "$(job release.yml stable-demo)"; }
suite_expect pass 'the stable demo comes from main only, never from a candidate or a dry run' only_main

suite_finish 'web demo'
