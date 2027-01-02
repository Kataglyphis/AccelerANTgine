# Continuous integration

The lanes, what each runs and the gates behind them. The commands and rules an agent needs first are in
[`AGENTS.md` § 5](https://github.com/Kataglyphis/AccelerANTgine/blob/develop/AGENTS.md#5-build-run-test).

## Rounds and the release

CI runs in the family's three tiers:

| Tier | When | What runs |
| --- | --- | --- |
| 1 | Every PR into `develop` or `main`, every push to `develop` (most gates on `main` too) | The cheap gates, the GCC x64 `build-test` part and the Pester suites |
| 2 | `nightly.yml` at 02:07 UTC, only when `develop` moved | Both x64 compilers with every part, the docs site and its publish, the clean-host check, `mutations.yml`, `code-quality-report.yml` and `windows-x64.yml` |
| 3 | A push to `main` | `release.yml`: the release from a candidate, or every lane first |

GCC is tier 1's one configuration: its `build-test` part is the Debug build and ctest alone, where clang's
adds the fuzz suite and a TSan build. `reusable-linux.yml` skips every other part when its caller passes
`build-test-only`. The clang leg, the docs job and the clean-host check are skipped on a PR and on a push
to `develop`. A called workflow sees its caller's event, so `release.yml`'s push to `main` still runs them.
`linux-x64.yml` has no push trigger on `main` for the same reason: the release calls it. `main` moves only
to a commit with a green `Nightly verdict`. The other four platform lanes run on request. The family's
rule, with the tokens, the hand start, the nightly round and the merge into `main`, is the hub's
[`branch-and-release-strategy.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/branch-and-release-strategy.md).
`gh workflow run nightly.yml --ref develop -f force=true` grades the head at once.
Here `[ci windows]` runs `windows-x64` and `windows-arm64-cross`, and `[ci arm64]` runs `linux-arm64` and
`windows-arm64-cross`. `[ci riscv64]` runs `linux-riscv64`, and `[ci all]` all four. A lane's README badge
shows only its runs started by hand; a requested run is listed under *On request*.

Every push to `main` is a release (`release.yml`): `v<version>` with every lane's packages. They come from a candidate that
`gh workflow run release.yml --ref develop -f candidate=true` built for the same commit
([how](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/release-build-once.md)). Without one, all lanes run first. The version check and the release job are two calls of the hub's `release-publish.yml`
([§ *The reusable release workflow*](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/branch-and-release-strategy.md#the-reusable-release-workflow)).
The release job's `collect:` options pick CPack's packages, the wheels and FFmpeg's sources, never a file from a `bundle/`.
The hub's collector suite runs them over uploads shaped like this repo's.
`gh workflow run release.yml --ref develop -f dry-run=true` proves it on `develop`.

The version is the `VERSION` of `project()` in `CMakeLists.txt`, the one source. The wheel reads it through
the regex provider of `pyproject.toml`, the MSIX through `Get-PackageVersion -Required`.
`scripts/linux/tests/test-version-single-source.sh` holds both to the hub's `version_util.sh`.

## The lanes

Files are kebab-case, one per platform and arch, with display names `<Platform> <Arch> · <what>`.

| Workflow | What it runs |
| --- | --- |
| `linux-x64.yml`, `linux-arm64.yml` | The containerized `reusable-linux.yml`, once per compiler |
| `windows-x64.yml` | The container build through the hub's `container-ci-windows.yml`, and a `pester-tests` job over `scripts/windows/tests/` plus the hub's `Repo.GeneratedArtifacts.Tests.ps1` and `CMakePresets.Integrity.Tests.ps1` |
| `windows-arm64-cross.yml` | The arm64 cross build, then the `windows-11-arm` run job |
| `linux-riscv64.yml` | The riscv64 cross build and its QEMU run |
| `lint-gates.yml` | The hub's lint gates and, [in the same job](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/one-lint-job.md), strict Ruff and ty, PowerShell with strict complexity, the lockfile audit, the Renovate wrapper and the submodule pins |
| `on-request.yml` | Starts the lanes a commit message's `[ci <lane>]` asks for |
| `nightly.yml` | Tier 2 through the hub's `nightly-gate.yml`, ending in the `Nightly verdict` job |
| `release.yml` | By hand on `develop`: a release candidate. Every push to `main`, with the stable browser demo at the end |
| `codeql.yml` | The hub's reusable CodeQL workflow for `actions`, `c-cpp`, `javascript-typescript` and `python`: Sundays at 04:07 UTC, every push to `main` and by hand |
| `mutations.yml`, `cxx-mutations.yml`, `fuzz.yml` | The mutation and fuzzing lanes below |
| `docs-linkcheck.yml` | Sphinx's external link check, Mondays and by hand |
| `web-demo.yml` | Builds the browser demo, checks it in Chrome and publishes it from `develop` ([how](webassembly.rst)) |
| `retry-disk-refusal.yml` | Re-runs one job that `prepare-linux-ci-host` refused for runner disk |
| `code-quality-report.yml` | `quality-report.sh`, nightly after the Linux x64 lane, and by hand |
| `security-audit.yml` | The audit lane below |
| `python-refactor.yml` | An on-demand preview that publishes nothing |
| `linux-gpu-candidate.yml`, `windows-gpu-candidates.yml` | GPU package candidates, by hand and in a release, checked on the CPU of a clean runner |
| `gpu-receipt.yml` | Files the receipt of a check on the owner's GPU, which a release needs ([how](execution_providers.rst)) |

`retry-disk-refusal.yml` lists every workflow that reaches `prepare-linux-ci-host`, `on-request.yml` and `release.yml`
included, and a new one gets a row. The one exception is `linux-gpu-candidate.yml`: a GPU package is named after the
run's attempt, so one job's re-run fails the checks of the other packages. After a refused GPU job, also inside a
release or an on-request run, choose *Re-run all jobs*.

Both Windows container callers request `submodules: 'true'`: their build inputs are direct submodules, while a
recursive checkout follows ANTfrastructure's documentation cycle.

Only the `on:` filters stay local, `script-suites` in `lint-gates.yml`, and the `[lint-gates]` table in
`quality-report.toml`. Every Pester
run takes the hub's `PESTER_VERSION`. `lint-gates.yml` runs the
same aggregator as `bash scripts/linux/run-lint-gates.sh`, against the same root. Every workflow follows the
hub's [workflow conventions](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/gate-history.md#six-fleet-workflow-conventions-workflow-lint).

## The Linux chain

`ci-run-all.sh` runs `ci-init.sh`, `ci-build-and-test.sh`, `ci-coverage.sh`,
`run-static-analysis-format.sh`, `ci-profile-bench.sh`, `ci-python-bindings.sh` (clang only),
the hub's `verify-test-reports.py --no-skips`, `ci-release.sh`, `ci-docs.sh` and `ci-finalize.sh`. Each runs on its own with the
arguments `ci-run-all.sh` passes it. The Linux lane runs one part per step (`--part build-test`,
`coverage`, `static`, `bench`, `python`, `skips`, `release`, `docs`), each through the hub's `run_gate`. A
red part names itself, and every part after a green build still runs. `all`, the default, runs them in
order and skips the rest after a failed build. The Cargo home lives in the workspace's `.cache/cargo`, so
it outlasts each part's container.

Locally every lane script runs through `bash scripts/linux/run-in-container.sh <command>`, the hub's
`run-in-ci-image.sh` with the sccache disk and S3 levels
([`sccache-standard.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/sccache-standard.md)).
Its runner sets `KATAGLYPHIS_IN_CONTAINER=1`; without it the lane scripts refuse to run. In CI the hub's container action sets it.

Eight entry scripts share `ci_parse_value_options` in `ci-common.sh`, backed by the hub's
`parse_cli_value_options`. Each lane keeps its accepted flags, defaults and last-value-wins order. An
unknown flag or a missing value fails before a product build starts. `test-ci-value-options.sh` covers all eight
modes and broken-map mutants. `lint-gates.yml` runs it on every pull request through the push hook's
`pre-push-checks.sh`, with every other suite in `scripts/linux/tests/`
([how the hub finds and runs them](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/test-tiers.md#a-consumers-script-suites)).
Among them are the suites of the GPU candidate scripts, whose own lanes start by hand only.

## Gates in the chain

Coverage has a floor per compiler. `ci-coverage.sh` fails below 83 % lines and 68 % branches with clang
(llvm-cov over `libAccelerANTgine.so`). With GCC it fails below 69 % and 50 % (gcovr over `Src/`) through
`check-coverage-floor.py`. The GCC summary is kept in `logs/coverage/`, since `ci-profile-bench.sh` wipes
`build/`. Each Linux leg uploads `test-reports-<arch>-<compiler>` (every JUnit report, the coverage
summary, the clang-tidy log). `quality-report.toml` reads the x64 ones from the nightly run of the same commit:
the report job runs inside `nightly.yml`, so it can wait for the reports of that run.

### Hardening

`myproject_ENABLE_HARDENING` is on by default, so every preset hardens. The release presets and every
clang-cl preset also set it. With GCC or Clang on Linux it adds:

- the hub's `Hardening.cmake` flags: `-D_FORTIFY_SOURCE=3`, `-fstack-protector-strong`,
  `-fstack-clash-protection`, `-fcf-protection` where the target supports it, and `_GLIBCXX_ASSERTIONS`;
- the same compile flags on the statically linked dependencies in `third_party/`, whose code ships
  inside the CLI;
- PIE executables and `-z relro -z now` links (`cmake/ProjectOptions.cmake`).

On clang-cl (the hidden `windows-clangcl`) it adds `/sdl /guard:cf` to the compile and
`/NXCOMPAT /DYNAMICBASE /guard:cf` to the link, with `/CETCOMPAT` on x64. `Build-Windows.ps1` grades
`AccelerANTgine.exe`, `AccelerANTgine_demo.exe` and `AccelerANTgine.dll` with the hub's
`Assert-PeHardening`: ASLR, high-entropy ASLR, DEP and the CFG bit. Android builds leave it off.

`ci-release.sh` looks into the `.deb`, the `.tar.gz` and the AppImage with the hub's
[ELF hardening gate](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/linux-build-basics.md#the-elf-hardening-gate):

| ELF | Required |
| --- | --- |
| `AccelerANTgine` (the CLI) | PIE (type `DYN` with `INTERP`), `GNU_RELRO`, BIND_NOW, `__stack_chk_fail`, a `__*_chk` import |
| `AccelerANTgine_demo` | PIE, `GNU_RELRO`, BIND_NOW, `__stack_chk_fail` |
| `libAccelerANTgine.so` | `GNU_RELRO`, BIND_NOW, `__stack_chk_fail`, a `__*_chk` import |

The demo calls no libc function `_FORTIFY_SOURCE` can bound, so it needs no `__*_chk` import. The gate
does not check CET or IBT notes, static linking, the other bundled libraries or the Flatpak.

### The Flatpak

`ci-release.sh` installs the finished Flatpak with the hub's `verify-flatpak-install.sh`. It starts
`AccelerANTgine --version`, then `--gst_check`, then the demo on the packaged model, and removes the app again.

### Warning census

On x64, `ci-run-all.sh --part build-test` grades `build/build.log` against
`scripts/linux/warning-census.txt`. A new warning fails, and so does a fixed one until its row is
lowered. Three `-Wno-error` keep only the warnings of nlohmann's module and Abseil's headers as warnings.
The rules are the hub's [warning census](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/gate-history.md#the-warning-census).

## Benchmarks

`ci-profile-bench.sh` fetches the locked DEIM model and runs `perfTestSuite` with
`KATAGLYPHIS_REQUIRE_MODEL=1` into `logs/perf/results.json`; a missing model or GenAI fails. Each Linux leg
uploads it as `perf-results-<arch>-<compiler>`. The hub's `bench-history` action compares it under the
keys `perf-x64-gcc`, `perf-x64-clang`, `perf-arm64-gcc` and `perf-arm64-clang` (artifacts
`bench-history-perf-<arch>-<compiler>`). That history warns and never gates, since hosted CPUs differ up to
twofold in wall time. The Windows lanes report under `perf-win-x64`, the host Profile run's
`dist/windows-x64/perf/results.json`, and `perf-win-arm64`, the staged suite's `results.json` on
`windows-11-arm` with the model staged beside it. Both set `KATAGLYPHIS_REQUIRE_MODEL=1` around the perf
run alone. The build container runs no perf suite, as it has no model.

`perf-cachegrind.py` then counts the instructions per iteration of `BM_PreprocessFrame`, `BM_DetectFrame`
and `BM_OnnxRunInferenceInPlace` at one ORT thread. The last one is the detector's call on one 3x640x640
frame, without the input copy. It runs `valgrind --tool=cachegrind --cache-sim=no` for 4 minus 2
iterations. A key fails when it leaves its entry in `perf/cachegrind-baseline.json` by more than
max(3 %, 3 x the recorded spread over at least 5 hosted runs), over or under. A speed-up past the floor
fails too, so the gain is kept in the baseline and cannot be lost again unseen. Every recorded spread is
under 1 %, so the 3 % floor rules. On x64 and arm64 a missing key, or a benchmark its entry lacks, fails the
lane. Any other arch only records, and a benchmark added to `BENCHES` warns until it is recorded.

`quality-report.sh --perf-host` times two-cats p50 and p95 per CPU provider through the demo's
`--detector-latency-runs`: CPU, XNNPACK and DNNL. DNNL is `not collected` where `libdnnl.so.3` is missing.
The CPU row also runs at ONNX Runtime's own thread default (`--threads 0`, `detector_cpu_ort_default`)
beside the shipped one. `shipped_ort_threads()` is the usable CPUs but one, 1 to 8, for intra- and inter-op
alike. It also times SmolLM2-135M's first token and decode rate through the C++ CLI and the Python binding.

## Mutation and fuzzing lanes

`mutations.yml` proves the gates can fail, in the nightly round and by hand. The hub's runner has no
PR-scoped mode, so it stays off tier 1. It and `code-quality-report.yml` keep their push and PR triggers
for the hub's consumer-lanes gate; on a PR and a push to `develop` the job is skipped and takes no runner. It calls the hub's `mutation-gates.yml` over
`scripts/linux/tests/lane-mutations.json`. The recipes cover the skip gate, the coverage floors, the
chain-only GenAI proof (`accelerantgine_assert_chain_genai`), the static-analysis gates and
the one version (`test-version-single-source.sh`).
Each runs through fixture inputs and stub tools on a hosted runner, and it builds no C++.

`cxx-mutations.yml` holds the recipes against `Src/` (`scripts/linux/tests/cxx-mutations.json`). Weekly and
on dispatch it builds the clang Debug tree once. It then proves each recipe in place on an incremental
rebuild (`scripts/linux/cxx-mutation-test.sh <ctest regex>`). On a small host run one recipe with `--only`.

`fuzz.yml` fuzzes every FuzzTest target in fuzzing mode (`linux-fuzz-clang`, through the hub's `fuzz.yml` and
`third_party/ANTfrastructure/linux/scripts/fuzztest-run.sh`).
Each target keeps a corpus in the Actions cache. It runs by hand, as a job `release.yml` waits for, so a
finding stops the release. It also runs on Tuesdays and Fridays at 5 minutes a target, which keeps the cache
entry inside its 7 unused days. A finding's reproducers are uploaded.

## Security audit

The lint job audits the lockfile on push and pull request, and `security-audit.yml` on Mondays and by
hand. Both scan `uv.lock` with the hub-pinned osv-scanner. The Rust bridge's lock,
`third_party/OxidANT/Cargo.lock`, is a submodule's: OxidANT's own audit reads it. A push or PR that adds a HIGH or CRITICAL advisory absent
from the base commit fails. The weekly and dispatched runs list every finding and upload
`security-audit.json`. Locally: `bash third_party/ANTfrastructure/linux/scripts/security-audit.sh`. The lint
gates enforce the hub's `sha-pin` workflow convention: every third-party `uses:` names a 40-hex commit SHA.

## The docs site

The site goes through the hub's `build-docs.yml`. The clang x64 build's `ci-docs.sh` writes it with the
coverage pages, and `reusable-linux.yml` uploads `docs/build/html/` as `accelerantgine-docs-site`. The
`docs` job of `linux-x64.yml` hands that to the hub. The hub adds its `.htaccess` and 404 page and fails on
a dead internal link or anchor. The clang leg runs in the nightly round and the release only, so the site is
built there too. Each of these runs publishes it, also one started by hand
(`publish-on-schedule`, `publish-on-dispatch`), with `SERVER`/`USERNAME`/`PW` mapped onto its `FTP_*`. `docs-linkcheck.yml` runs Sphinx's external link check over the written
pages every Monday and by hand, so an external 403 never holds back a develop run.
The two browser demos are sites of their own: `web-demo.yml` publishes `/develop/`, and `release.yml` publishes
`/stable/` after the release ([WebAssembly](webassembly.rst)). The rest is in the hub's
[`docs-sites.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/docs-sites.md#the-reusable-workflow).

## The Windows lanes

Both Windows lanes call the hub's reusable `container-ci-windows.yml`.

`windows-x64.yml` runs `Build-Windows.ps1 -WorkspaceDir C:\ws -BuildTargets
clangcl-debug,clangcl-profile,clangcl-release -StageTests -Coverage` in the family image, on the hub's bind mount
(`D:\ws` to `C:\ws`). The tar-pipe of `Invoke-ContainerBuild.ps1` stays the local entry point. Its
`host-command` runs `Start-Windows.ps1` for each configuration on the runner host, which has the desktop
the container lacks. `-Config Release` runs the suites `-StageTests` built in Release, from
`dist\windows-x64-tests`, through the `Invoke-StagedTests.ps1` the arm64 run job uses. It fails on a failed
or an empty verdict. The hub then
[installs the MSI, the MSIX and the setup](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/windows-installed-package-check.md)
on the runner. In each, `AccelerANTgine_demo.exe --onnx-only` must load the packaged ONNX Runtime.
`dist/windows-x64` uploads as `AccelerANTgine-windows-x64`.

clangcl-release reads a PGO profile. `windows-pgo.yml` trains it: `Build-Windows.ps1 -PgoTrain` builds
clangcl-release instrumented (the `Pgo` section of `Build-Windows.config.psd1`) and runs
`perfTestSuite.exe --benchmark_min_time=0.2s`. It merges the profiles into `pgo\AccelerANTgine.profdata`, which
uploads as `AccelerANTgine-pgo-profile` and is kept 30 days. The training runs in the nightly round, on
`[ci windows-pgo]`, `[ci pgo]` or `[ci windows]`, and by hand. The first job of `windows-x64.yml` finds `develop`'s
newest unexpired profile through the Actions API and uploads it into its own run as `pgo-profile-input`. A profile
from another branch or a fork is never read, since any run can upload an artifact of that name. The build job
unpacks it into `pgo\` before the container starts. Without one, the build warns and builds without PGO. The
arm64 cross build reads none, since the profile records the host's x64 code. The rest is in the hub's
[`cmake-product-build.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/cmake-product-build.md#pgo).

`windows-arm64-cross.yml` is one `uses:` onto the same workflow. It runs `Build-Windows.ps1 -TargetArch
arm64 -BuildTargets clangcl-release,clangcl-debug -SkipFormat` in the family image's arm64 bundle. The
format steps are the x64 lane's, since they read the source, not the target. The hub's arch gate then
grades `dist/windows-arm64`, and `windows-11-arm` runs `AccelerANTgine.exe` from the bundle and from the installed
MSI, MSIX and setup. The image's runtime bundle as a whole is not this lane's to gate: the hub proves it in its own `windows-arm64.yml`.

On a cross build `Build-Windows.ps1`:

- refuses every target but clangcl-release and clangcl-debug, before the log opens. The hub's
  `Sanitizers.cmake` picks Debug's aarch64 ASan runtime by `CMAKE_SYSTEM_PROCESSOR`. Profile's
  benchmarks stay host-only;
- stages the Debug (ASan) suite as `commitTestSuite-debug.exe` with Microsoft's aarch64 ASan runtime
  beside it. Its `tests.json` entry names `debug_crt`, so `Invoke-StagedTests.ps1` puts the runner's /MDd
  debug CRT and ucrtbased.dll on `PATH`; neither is redistributable;
- configures with the hub's `Get-CrossConfigureArgs -Corrosion` and builds into
  `build-clangcl-release-arm64`;
- ships the `aarch64` MSI, ZIP and NSIS setup and the arm64 MSIX, whose manifest takes `__ARCH__`. The
  setup's own stub is x86, which Windows on Arm emulates;
- with `-StageTests`, which the lane passes, builds the commit, compile, fuzz and perf suites in Release
  (`KATAGLYPHIS_RELEASE_TESTS`). It stages them with their DLL closure, the hub's
  `Invoke-StagedTests.ps1` and a `tests.json` in `dist\windows-arm64-tests`. The three gtest binaries count
  by their summaries, the benchmarks by exit code (`--benchmark_min_time=0.05s`).

That Release tree is also the packaged one, so the suites must install nothing. FuzzTest is added
`EXCLUDE_FROM_ALL`, which drops its install rules, and gtest gets `INSTALL_GTEST OFF`.

Both arches ship the same product. clangcl-release configures `KATAGLYPHIS_PACKAGE_DLL_DIR`, the hub's
`kataglyphis_install_package_dlls`, and fills it after the build with `Copy-PeImportClosure` over
`AccelerANTgine.exe` and `AccelerANTgine.dll`. The search runs in the order of
`Get-ProductDllSearchPath`: the chain ONNX Runtime, the image's `C:\runtime\bin`, then the target's VC++
runtime. The CPack installers and the portable bundle in `dist/windows-<x64|arm64>/bundle` carry that
closure, and G6 proves the ORT in each. The bundle is the hub's `New-PortableBundle
-RequireCompleteInstall`: a DLL its closure has to add to the install tree fails the build, because every
installer packs that tree. The MSIX ships the bundle's `bin\` whole. Its manifest names both programs, since
Windows starts no other, and gives each an alias for any shell. The MSIX is signed through the hub's
`Invoke-MsixPackage -Sign -SigningRoot` with the first `*.pfx` at the repository root and
`MSIX_PFX_PASSWORD`. With no `.pfx` there the step warns and the package stays unsigned.

## The riscv64 lane in detail

`linux-riscv64.yml` ("Linux riscv64 · cross build + test") is one `uses:` onto the hub's
`container-ci-riscv64.yml`. Its container half is `bash scripts/linux/ci-riscv64-test.sh`: the hub's
`riscv64_cross_env`, then the `linux-riscv64-cross` preset (Debug,
`Rust_CARGO_TARGET=riscv64gc-unknown-linux-gnu`), ctest, and `fuzzTestSuite`. It runs every ctest entry of
the commit, compile and fuzz suites, then `fuzzTestSuite` once more as a whole, against the image's riscv64
GStreamer and ONNX Runtime. The cross clang is the image's distro clang 22, since its own clang 23 is
X86-only. It has no riscv64 compiler-rt, so the preset turns ASan, UBSan, coverage and TSan off. The sysroot
and container commands are on the hub's
[riscv64 page](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/riscv64-cross-test-lanes.md).

## The wrappers

These scripts are wrappers, not implementations: change behaviour upstream, not here.

| Script | Upstream driver |
| --- | --- |
| `scripts/linux/ci-common.sh` | `third_party/ANTfrastructure/linux/scripts/01-core/` and `third_party/ANTfrastructure/linux/scripts/lib/cli-value-options.sh`; without the hub it stops, with no fallback |
| `scripts/linux/ci-coverage.sh` | `third_party/ANTfrastructure/linux/scripts/lib/coverage.sh`: gcovr for GCC, llvm-cov for clang |
| `scripts/linux/run-static-analysis-format.sh` | `third_party/ANTfrastructure/linux/scripts/lib/code-quality.sh`; every analysis runs through `third_party/ANTfrastructure/linux/scripts/01-core/gates.sh` with its tools `require_tools`'d, never skipped: no tool, no green lane |
| `scripts/linux/ci-build-and-test.sh` | `third_party/ANTfrastructure/linux/scripts/lib/cmake-build.sh` + `third_party/ANTfrastructure/linux/scripts/lib/ctest-run.sh` |
| `scripts/linux/ci-profile-bench.sh` | `third_party/ANTfrastructure/linux/scripts/lib/cmake-build.sh`; the perf/benchmark run stays local |
| `scripts/linux/renovate-local.sh` | `third_party/ANTfrastructure/linux/scripts/renovate-local.sh` (passes this repo's root) |
| `scripts/linux/ci-docs.sh` | `third_party/ANTfrastructure/linux/scripts/lib/docs-build.sh`, its steps called one by one so the test-result pages exist before Sphinx reads them |
| `scripts/linux/ci-release.sh` | `third_party/ANTfrastructure/linux/scripts/lib/cmake-build.sh` + `third_party/ANTfrastructure/linux/scripts/lib/app-packaging.sh`; `load_project_metadata` and `ensure_flatpak_tools` stay local |
| `scripts/linux/ci-finalize.sh` | `third_party/ANTfrastructure/linux/scripts/01-core/bind-mount-ownership.sh`'s `fix_bind_mount_ownership` |
| `scripts/linux/run-in-container.sh` | `third_party/ANTfrastructure/linux/scripts/run-in-ci-image.sh`, with named Cargo and sccache volumes |
| `scripts/linux/run-lint-gates.sh` | `third_party/ANTfrastructure/linux/scripts/run-lint-gates.sh` over this repo's root |
