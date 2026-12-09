# AGENTS.md

Guidance for coding agents (and new contributors) working in AccelerANTgine.

**Reuse before adding Bash or PowerShell code.** Search this repository and every direct
submodule, including `third_party/ANTfrastructure`, for an existing implementation. Call or
extend its canonical owner, passing project-specific values as arguments. For new behavior
needed by multiple consumers, create or extend one shared owner module and call it here.
Keep unique product logic in this repository.

Laid out per the hub's [`AGENTS.md.template`](third_party/ANTfrastructure/shared/templates/AGENTS.md.template):
what would be true in another project is linked in § 2, the rest is written out in § 4.

## 1. What this project is

A C++23 inference library, ONNX Runtime for inference and GStreamer for media, with three
surfaces: a C API for native embedders, Python bindings and a CLI. It builds with CMake presets,
and C++23 named modules (`.ixx`) shape most of its tooling.

| Path | What lives there |
| --- | --- |
| `Src/` | The library: `onnx_inference_engine`, `yolo_detector`, `gstreamer_pipeline`, `gstreamer_runtime`, `webrtc_streamer`, `toml_config`, `config_loader`, `inference_lib`, `text_generation`, `execution_provider`, `config_error`, `log`, `kataglyphis_c_api` (the embedder-facing ABI) and `Src/rusty_code/`. The CLI (`cli_main.cpp`) and the demo (`inference_demo.cpp`, `AccelerANTgine_demo`) are programs of their own, built only when this is the top-level project, so the library carries no `main()` |
| `Bindings/` | Python bindings (`Bindings/python`, tests in `Test/python`) |
| `Test/` | The five C++ suites `commit`, `compile`, `fuzz`, `golden` and `perf` (`docs/source/development_workflow.rst` § *The Suites*); `common/`, the helpers that generate their ONNX models; `contract/`, the text contract sources; `cmake/`, the discovery helpers |
| `scripts/linux/` | The `ci-*.sh` chain run by `ci-run-all.sh`, the lint, analysis and Renovate wrappers, the `scripts/linux/lib/antfrastructure.sh` bootstrap |
| `scripts/windows/` | `Build-Windows.ps1` + its `Build-Windows.config.psd1` table, `Build-PythonBindings.ps1`, the entry points (`Start-Windows.ps1`, `Invoke-Container*.ps1`, `Show-BuildHelp.ps1`), the `Resolve-BuildModule.ps1` bootstrap, the Pester suite in `tests/` and `generated-artifacts.txt`. `modules/` holds only `WindowsGpuCandidate.Common` |
| `third_party/ANTfrastructure` | The submodule owning every reusable script, module and doc |
| `third_party/ModelANT` | The pinned, data-only inference contract used by the C++ regression suite; model weights remain release downloads |

OmniAccelerANT's Flutter plugin `packages/kataglyphis_native_inference` `add_subdirectory()`s this checkout
at `third_party/AccelerANTgine`, so an app sees a change here only after that superproject takes it.

## 2. What ANTfrastructure owns — links only

**Do not restate these procedures here.** Start at
[`third_party/ANTfrastructure/docs/INDEX.md`](third_party/ANTfrastructure/docs/INDEX.md), which maps
topic → owning document.

| Topic | Where |
| --- | --- |
| Wiring this repo to ANTfrastructure, and the calling conventions | `third_party/ANTfrastructure/docs/adopting-in-a-new-project.md` |
| Linux container builds | `third_party/ANTfrastructure/docs/linux-build-basics.md` |
| Cross-compilation chain and its failure classes | `third_party/ANTfrastructure/docs/linux-cross-builds.md`, `third_party/ANTfrastructure/docs/cross-build-verification.md` |
| The Windows image, its entrypoint and known traps | `third_party/ANTfrastructure/docs/windows-builds.md` |
| The Windows arm64 cross lane | `third_party/ANTfrastructure/docs/windows-cross-builds.md` |
| The riscv64 cross lane | `third_party/ANTfrastructure/docs/riscv64-cross-test-lanes.md` |
| ONNX Runtime's one source (the chain build) and the G6 census | `third_party/ANTfrastructure/docs/onnxruntime-single-source.md` |
| Bind mount vs tar-pipe, Dev Drive filter setup, container reuse | `third_party/ANTfrastructure/docs/windows-container-build-performance.md` |
| sccache across build hosts | `third_party/ANTfrastructure/docs/windows-build-resources.md` § *Two cache levels*, `third_party/ANTfrastructure/linux/sccache-s3/README.md` |
| clang-format / clang-tidy / cmake-format and the canonical configs | `third_party/ANTfrastructure/docs/code-quality-tooling.md`; cmake-format uses the hub's locked uv tool project |
| Job counts, per-job memory, why a build got OOM-killed | `third_party/ANTfrastructure/docs/build-parallelism-memory-tuning.md` |
| The five shell-safety bug classes | `third_party/ANTfrastructure/AGENTS.md` § *Shell safety conventions* |
| Code comments: one line, only the why; API docs short; gated | `third_party/ANTfrastructure/AGENTS.md` § *Comments: one line, only the why* |
| Searching the tree: `rg`, not `grep -r` | `third_party/ANTfrastructure/AGENTS.md` § *Searching the tree: ripgrep (`rg`)* |

**These scripts are wrappers, not implementations**: change behaviour upstream, not here.

Each wrapper's driver: [`ci.md` § The wrappers](docs/source/ci.md#the-wrappers).
`ci-common.sh` stops without the hub, with no fallback, and every analysis of `run-static-analysis-format.sh`
`require_tools` its tools: no tool, no green lane.

- CI uses the hub's composite actions and reusable workflows, not hand-written `docker run` blocks.
- Keep the PowerShell lint job's module installation in the hub's retrying bootstrap. Windows
  source-structure tests use the hub's `Get-TestScriptAst` and share `BuildAstFixture.psm1`.
- CMake modules: this repo's `cmake/` first, then the hub's, so a local module of the same name
  wins. Local `cmake/` holds only this project's policy (`ProjectOptions.cmake`, `CPackOptions.cmake`,
  `SystemLibDependencies.cmake`, `OrtPackageVariant.cmake`, `fuzztest_compat/`);
  everything else resolves from [`third_party/ANTfrastructure/cmake`](third_party/ANTfrastructure/cmake/README.md).
- Every hub PowerShell module declares `#requires -Version 7.0`, so the Windows entry scripts do too:
  launch with `pwsh`, never `powershell`.
- Composite actions resolve at `@develop`, so a hub change a workflow depends on is pushed **before**
  the consumer change.
- `scripts/windows/Resolve-BuildModule.ps1` and `scripts/linux/lib/antfrastructure.sh` find the
  submodule. Both are body-mode copies of the hub's templates
  ([`third_party/ANTfrastructure/shared/config/README.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/shared/config/README.md#the-template-trees-are-owners-too)):
  change the template upstream, then copy it. PowerShell resolves a module from the hub first, then
  from `scripts/windows/modules/`.

## 3. Critical invariant: submodule pins

Builds are only supported against the **recorded submodule gitlinks**, the commits CI builds
green. `git submodule update --checkout --recursive` restores every pin. If a drifted submodule
is what you want, update the gitlink and fix the fallout in the same change.

- The abseil `FetchContent` pin in `third_party/CMakeLists.txt` must stay at or above the `absl_TAG`
  that `third_party/FUZZTEST/cmake/BuildDependencies.cmake` pins: this declaration wins, and an older
  Abseil lacks targets FuzzTest links (`absl::random_mocking_access`). Re-check `cmake/fuzztest_compat/`
  on every move of either.
- A FetchContent archive carries `URL_HASH SHA256=` of the exact URL it names. Renovate refuses to
  move a hashed archive, so move the URL and its hash together by hand; a stale hash fails configure
  with `does not match expected value`.
- `third_party/ANTfrastructure`'s own nested submodule is a build input: the locked `docs` group
  installs the family's Sphinx theme from
  `third_party/ANTfrastructure/third_party/DocumANTation/sphinx-kataglyphis-theme`. A
  `git submodule update --init` without `--recursive` breaks the docs build.
- `third_party/ModelANT/contracts/inference-v1.json` is embedded into the C++ tests through
  `kataglyphis_embed_text_file`, a char array, never a string literal (MSVC refuses one over 16380
  bytes). A contract pin bump keeps the preprocessing and decode replays; never regenerate expected
  tensors or boxes from the C++ implementation being tested.

`.github/workflows/submodule-pins.yml` runs the hub's pin suite when `.gitmodules` or `third_party/**`
moves; its checkout needs `submodules: true`. It does not check the couplings above; that is on you.

## 4. Pitfalls specific to this project

The why and the detail behind each rule: [`docs/source/engineering_notes.md`](docs/source/engineering_notes.md).

### Inference

- **GStreamer bytes must pass through `preprocess_frame`**; synchronous and asynchronous detection use
  `detect_frame`. Never reinterpret frame bytes as floats. The stretch/letterbox policy belongs to
  `YoloConfig`, not a guessed tensor length ([`inference_preprocessing.rst`](docs/source/inference_preprocessing.rst)).
- **`decode_detections` is the one way from raw rows to boxes, and it cuts them to the frame.** Never
  cut, sort or filter outside the decoder.
- The engine returns dense FLOAT outputs only; check value kind, element type, shape and pointer before
  copying. New error enum values append to the existing ones and are exported by the Python bindings.
- Asynchronous errors stay observable (`last_error()`, `set_error_callback`, `has_ended()`, `stream_error()`).
- **The C API is the ABI surface.** `Src/kataglyphis_c_api.{h,ixx,cpp}` and `kataglyphis_export.h` are what
  the native plugin links against. `kataglyphis_text_options` is sized: append fields only, read each only
  when `struct_size` covers it, and update the `sizeof`/`offsetof` asserts in `Test/compile` (C++ and C17)
  with every layout change ([`text_generation.rst`](docs/source/text_generation.rst)). `knt_push_frame` is the
  plugin's, not part of it. A signature change breaks a consumer one superproject up, which no build here catches.
- **An execution provider the runtime lacks is `ProviderUnavailable`, never plain CPU**, with ORT's reason in
  `provider_error()`.
- **MIGraphX is AMD's plugin module, reached by registration alone.** Its policy is the hub's exact
  `Src/ort_plugin_eps.hpp`: never edit that copy, change the hub. Register it once per process as `MIGraphX`,
  never unregister, and append one device with the option `device_id` alone; no by-name append comes first. A
  non-empty `ORT_AMDGPU_EP_ROOT` without the module is an error, never a fallback.
- Shared facts have one owner: edit the COCO names (`resources/coco-classes.txt`) in the hub; the demo's
  model path and layout come from `inference_config.toml` or `--config`; `ExecutionProvider` and
  `ConfigError` each have one definition. A pipeline builder quotes every path (`quote_pipeline_value`).
- Library and CLI diagnostics go through `kataglyphis::log`, which release (`NDEBUG`) builds limit to
  warnings and errors; never add a direct `g_print`, `printf` or `std::cout` diagnostic to `Src/`.

### Build and toolchain

- **ONNX Runtime is REQUIRED and must be the family's chain build.** Never add back a fallback path, a
  pkg-config probe or a "download it" hint; point `ONNXRUNTIME_ROOT` at a chain-built prefix. What ships
  passes the hub's G6 census.
- **Rust is in every build, with no switch.** Never add back a `RUST_FEATURES` option, a `USE_RUST` define
  or a Rust-less preset.
- Presets are per-compiler and per-sanitizer (`linux-{debug,profile,RelWithDebInfo,release}-{clang,GNU}`,
  `linux-debug-clang-tsan`, `linux-fuzz-clang`, `linux-riscv64-cross`, `x64-ClangCL-Windows-*`,
  `x64-MSVC-Windows-{Debug,Release}`); gcovr reads only GCC output, llvm-cov only clang.
- `.ixx` files are first-class sources: tooling that globs C++ sources must include them.
- Both module targets (`nlohmann_json_modules`, `tomlplusplus_modules`) are PIC, and must stay so: a
  BMI flag the importer must agree with.
- Every LLVM tool that reads clang's output must be the compiler's own; on Windows that is the
  `clang-tidy.exe` beside `CMAKE_CXX_COMPILER`.
- Static analysis reports; it never rewrites: no `-fix`, and run it on a clean worktree. clang-tidy and
  scan-build are skipped for GCC on purpose: its `compile_commands.json` carries module flags clang-tidy cannot parse.
- **A warning in a product target is an error** (`-Werror`, `/WX`; tests and fuzzers may warn). Fix a new
  warning and never raise its row in `scripts/linux/warning-census.txt`; lower a fixed one in the same commit.
- llvm-cov coverage is `linux-debug-clang`'s, one profile per process (`%p` in `LLVM_PROFILE_FILE`).
- Windows media DLL staging has one owner: `Copy-BuildMediaRuntime` over the hub's `Copy-MediaRuntimeBundle`;
  never add a second DLL copier. DirectML comes from the chain ONNX Runtime install.

### Tests and sanitizers

- **On Linux no test may skip, and UBSan is fatal.** Windows allows exactly the staged manifest's
  `allowed_skips`; a skip off the list, or a listed test that runs, fails the lane.
- The `golden` ctest label needs the real model and never skips. Re-record
  `Test/golden/two_cats_cpu.json` with the demo after a model or preprocessing change, never by hand.
- The tests generate their ONNX and tiny GenAI models; the `*.onnx` guard in `.gitignore` stays.
- A GStreamer test skips only for a missing element; a new element a test needs goes into
  `Copy-ImageGStreamerTestPlugins`.
- On clang-cl the fuzz suite is built without ASan and keeps UBSan as traps; Linux keeps ASan on it.
- The TSan run ignores uninstrumented modules; without `--privileged` TSan dies at start.
- `-RunWebRtcSmoke` stays opt-in on Windows, whose image has no `webrtcsink`. The Windows suites find their
  DLLs through `ENVIRONMENT_MODIFICATION`, with the chain ORT beside them.
- Every ctest run refuses an empty tree: `--no-tests=error` on Linux, `CTEST_NO_TESTS_ACTION=error` on Windows.
- perf is optional in `ci-profile-bench.sh`, and CI cannot open perf events.

### Python

- The Python module runs without the GIL on the image's free-threaded Python, so its locks are
  load-bearing: `OnnxInferenceEngine` and `YoloDetector` each hold a `std::shared_mutex`, shared by runs
  and taken alone by `initialize`; every bound field takes `nb::lock_self()`; binding code copies Python
  arguments before it releases the GIL. A new bound class with mutable state needs the same.
- The tracked stub `_core.pyi` must match the wheel's: after a binding change, copy the built one over it.
- Python static analysis is strict on push: never add a ty ignore or rule override to pass it.

### Packaging

- Every package carries `THIRD-PARTY-NOTICES.txt`, written at install time from
  `packaging/third-party/components.json` ([`third_party_licenses.rst`](docs/source/third_party_licenses.rst)).
  A shipped binary with no license source fails the install: name a new dependency there, never relax the gate.
- Windows packaging selects ONNX Runtime licence texts from an image wheel whose DLL is byte-identical to the
  chain runtime, installs both texts, and checks the install tree, ZIP and MSIX.
- The Linux packages carry the image's own GStreamer, never the distro's. A new element in a pipeline goes into
  `locate_elements()` (`Src/webrtc_streamer.cpp`), its plugin into `_gst_plugins` (`cmake/CPackOptions.cmake`)
  and, for the Windows GPU packages, into `Get-ImageGStreamerPackagePlugins` (`Build-Windows.ps1`).
- A package with plugins scans its registry through its own `gst-plugin-scanner`; never set
  `GST_REGISTRY_FORK=no` for one.
- The MSIX stages the project LICENSE apart from the bundle's `bin` and verifies its payload; a missing
  makeappx, manifest or logo fails a build that selects it (`-SkipMSIX` opts out). The Windows executables
  carry `images/faviconNew.ico` through the shared CMake resource helper.
- The Linux GPU hardware profile checks the demo from each candidate DEB, tarball and AppImage; keep all three required.
- Both Windows container wrappers pass root-only exclusions to the shared runner; never enumerate inbound files
  privately or use recursive tar exclusions for those root names.
- One binary is tracked on purpose, `images/Engine_logo.bmp`; models never are, and no LFS is introduced.
  `models/models.lock` and the hub's `fetch-data-lock.py` are the only way in.

## 5. Build, run, test

Prefer local runs: [how](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/consumer-image-contract.md#run-it-locally-first).

Programs: the CLI `AccelerANTgine_cli` (`cli_main.cpp`) and the demo `AccelerANTgine_demo`
(`inference_demo.cpp`), installed when this is the top-level project. The CLI's `--webrtc` exits 1 when the stream
fails and 0 on a stop signal or a finite source's end.

The whole Linux CI chain, `bash scripts/linux/ci-run-all.sh`, runs `ci-init.sh` → `ci-build-and-test.sh` → `ci-coverage.sh` → `run-static-analysis-format.sh` →
`ci-profile-bench.sh` → `ci-python-bindings.sh` (clang only) → `check-junit-skips.py` → `ci-release.sh` →
`ci-docs.sh` → `ci-finalize.sh`; `--part <name>` runs one. Each lane keeps its accepted flags; an unknown flag or
a missing value fails before a product build starts ([`ci.md` § The Linux chain](docs/source/ci.md#the-linux-chain)).

Gates you must not weaken ([`ci.md`](docs/source/ci.md#gates-in-the-chain)):

- Coverage floors: raise coverage with tests, never lower a floor. Hardening: never drop a check to pass a package.
- The instruction-count gate (`perf-cachegrind.py`) fails in both directions. Re-record after an intended change with `perf-cachegrind.py --summarize <cachegrind.json from 5+
  CI runs>`; never widen an entry by hand.
- `mutations.yml` and `cxx-mutations.yml` prove the gates: add a recipe with every new gate, and with every new
  decode or preprocessing rule.

`bash scripts/linux/quality-report.sh` measures this checkout; `--compare previous-develop` grades it (exit 0 ok,
1 regressed, 2 incomplete). A regressed verdict on develop is fixed or recorded in `BACKLOG.md` before new feature
work. `--perf-host` refuses a dirty tree, a loaded host or a running image chain, so run it as a
`systemd-run --user` unit (hub `third_party/ANTfrastructure/docs/fleet-health.md` § perf-host).

**Dependency upgrades are Renovate as a local CLI, and nothing else**
([`dependency-updates.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/dependency-updates.md)).
CI verifies the wrapper and config; upgrades stay explicit. Moving FUZZTEST's gitlink may raise the abseil
pin's floor (§ 3).

```bash
bash scripts/linux/renovate-local.sh                     # report (default: every manager this tree has)
bash scripts/linux/renovate-local.sh --managers pep621   # the pyproject pins
bash scripts/linux/renovate-local.sh --managers custom.regex  # the CMake pins in third_party/CMakeLists.txt
bash scripts/linux/renovate-local.sh --apply --dry-run   # the plan
bash scripts/linux/renovate-local.sh --apply             # gitlinks, manifests and their locks
```

The git hooks are the hub's pair, once per clone: `git config core.hooksPath
third_party/ANTfrastructure/shared/linux/templates/git-hooks`. A push then runs `scripts/linux/run-lint-gates.sh`
and `scripts/linux/pre-push-checks.sh`. The pre-commit framework cannot install beside `core.hooksPath`, so run
`.pre-commit-config.yaml` by hand (`docs/source/development_workflow.rst` § *Static Analysis And Formatting*).

Windows:

```powershell
pwsh -NoProfile -File .\scripts\windows\Build-Windows.ps1
pwsh -NoProfile -File .\scripts\windows\Build-PythonBindings.ps1
```

`Start-Windows.ps1 -Config Debug|Profile|Release` runs on the host what a build produced: the CLI check, then
that configuration's suites, from the build directory `Build-Windows.config.psd1` names
(`Get-BuildConfigurationRow`, as `Build-Windows.ps1` reads it). `Invoke-ContainerBuild.ps1`,
`Invoke-ContainerPythonBindings.ps1` and `Show-BuildHelp.ps1` are the other entry points; none starts the
application ([`windows_workflow.rst`](docs/source/windows_workflow.rst)).

CI: a push or PR runs Linux x64 and the gates; the other lanes run on request (`[ci windows]`, `[ci arm64]`,
`[ci riscv64]`, `[ci all]`); every push to `main` is a release. Lane by lane: [`docs/source/ci.md`](docs/source/ci.md).

| Workflow | What it runs |
| --- | --- |
| `linux-x64.yml`, `linux-arm64.yml` | `reusable-linux.yml` once per compiler |
| `windows-x64.yml`, `windows-arm64-cross.yml` | The hub's `container-ci-windows.yml`; x64 adds a `pester-tests` job |
| `linux-riscv64.yml` | The riscv64 lane below |
| `lint-gates.yml`, `submodule-pins.yml` | The hub's reusable lint and pin lanes |
| `powershell-quality.yml` | PowerShell complexity, strict on push and PR (15 cyclomatic, 5 nesting, 80 lines per function, `scripts/`): refactor into named functions, never raise a limit |
| `on-request.yml` | Starts the lanes a commit message's `[ci <lane>]` asks for |
| `release.yml` | Every push to `main` |
| `mutations.yml`, `cxx-mutations.yml` | The gate and `Src/` mutation recipes |
| `fuzz.yml` | Fuzzing mode; a finding stops the release |
| `docs-linkcheck.yml` | Sphinx's external link check, Mondays and by hand |
| `retry-disk-refusal.yml` | Re-runs one job refused for runner disk; never `On request`, `release.yml` or a GPU candidate |
| `code-quality-report.yml` | `quality-report.sh` |
| `security-audit.yml` | The hub's lockfile audit |
| `python-static.yml` | Strict Ruff and ty |
| `python-refactor.yml` | An on-demand preview that publishes nothing |
| `renovate-entrypoint.yml` | Checks the Renovate wrapper and config |
| `linux-gpu-candidate.yml`, `windows-gpu-candidates.yml` | Dispatch-only, unverified GPU package candidates |

The version is `CMakeLists.txt`'s `project()` `VERSION`, the one source.

### The riscv64 lane

Cross-built on amd64, tested under QEMU
([`riscv64-cross-test-lanes.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/riscv64-cross-test-lanes.md)):
`bash scripts/linux/ci-riscv64-test.sh` builds the `linux-riscv64-cross` preset and runs the Debug commit,
compile and fuzz suites. No ASan, UBSan, coverage, TSan or perf suite: the cross clang has no riscv64
compiler-rt, and timing under QEMU measures QEMU. Detail: [`ci.md`](docs/source/ci.md#the-riscv64-lane-in-detail).

## 6. Docs owned by this repo

**`run-lint-gates.sh --agents-drift` holds this file to the tree**: section 1 names every package and
module, section 5 every workflow and program, the docs build list every page, and `BACKLOG.md` every open
`LAI-A` ID. A finding is fixed by naming the thing, never by an exception.

**Write docs like a developer: short and precise** ([the hub's rules](third_party/ANTfrastructure/docs/writing-docs.md)).
State what a thing does, how to run it and what breaks; no filler, no marketing, no repetition.

- `README.md` is the short overview of the family's
  [README rule](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/repository-family.md#the-readme-rule);
  `pyproject.toml` makes it the wheels' long description, so its links are absolute URLs. Installing, the Rust
  crate and the Python bindings are in `getting_started.rst`; the suites, profiling, static analysis and tools in
  `development_workflow.rst`; the Windows container build and the host run in `windows_workflow.rst`; features
  and dependencies in `overview.rst`; frame/model contracts and errors in `inference_preprocessing.rst`; CI in
  `ci.md`; the pitfalls' detail in `engineering_notes.md`.
- Hand-written Sphinx sources live in `docs/source/`, except `graphviz_files.rst`, the snapshot every
  `ci-docs.sh` rewrites; what else it writes is untracked. `docs/packaging/WelcomeFile.txt` is the CPack
  welcome page. Doxygen via `Doxyfile.in`; coverage config in `gcovr.cfg`.
- `CHANGELOG.md`: note anything that moves the C ABI; OmniAccelerANT gets it with its next pin bump.
- Update docs in the same PR as the behaviour.
