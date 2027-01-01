# AGENTS.md

Rules and commands for agents and contributors in AccelerANTgine. The linked pages hold the why.

## 1. What this project is

A C++23 inference library: ONNX Runtime runs the models, GStreamer carries the media, WebRTC streams
the result. Its surfaces are a C API, Python bindings and a CLI. Most sources are named modules (`.ixx`).

| Path | What lives there |
| --- | --- |
| `Src/` | The library. Modules: `onnx_inference_engine`, `yolo_detector`, `gstreamer_pipeline`, `gstreamer_runtime`, `webrtc_streamer`, `toml_config`, `config_loader`, `inference_lib`, `text_generation`, `execution_provider`, `config_error`, `config_file`, `log`, `kataglyphis_c_api`. The CLI (`cli_main.cpp`) and the demo (`inference_demo.cpp`) build only at top level |
| `Bindings/python/` | The nanobind module `kataglyphis_inference`; its tests are in `Test/python/` |
| `Test/` | The C++ suites `commit`, `compile`, `fuzz`, `golden` and `perf`; `common/` generates their ONNX models; `contract/` holds the text contract sources |
| `Web/` | The browser demo's page ([WebAssembly](docs/source/webassembly.rst)) |
| `cmake/` | This project's CMake policy only; every other module resolves from the hub |
| `scripts/linux/`, `scripts/windows/` | Thin wrappers over hub drivers, and this project's payload |
| `third_party/ANTfrastructure/` | The hub submodule: every reusable script, module and doc, and the shared C++ headers (`shared/native/`) |
| `third_party/OxidANT/` | The Rust submodule, linked into the library |
| `third_party/ModelANT/` | The pinned, data-only inference contract the C++ tests read |

## 2. What ANTfrastructure owns — links only

Start at the hub's [INDEX](third_party/ANTfrastructure/docs/INDEX.md): it maps each topic to its page.
Follow the [rules for every family repository](third_party/ANTfrastructure/AGENTS.md#rules-for-every-family-repository):
reuse the hub first, one-line why-comments, `rg`, PRs against `develop`, Renovate, local runs in the image.

| Topic | Where |
| --- | --- |
| Wiring this repo to the hub; the bootstrap copies | [adopting-in-a-new-project](third_party/ANTfrastructure/docs/adopting-in-a-new-project.md), [shared config](third_party/ANTfrastructure/shared/config/README.md) |
| Linux, cross and Windows container builds | [linux-build-basics](third_party/ANTfrastructure/docs/linux-build-basics.md), [linux-cross-builds](third_party/ANTfrastructure/docs/linux-cross-builds.md), [windows-builds](third_party/ANTfrastructure/docs/windows-builds.md), [windows-cross-builds](third_party/ANTfrastructure/docs/windows-cross-builds.md), [riscv64-cross-test-lanes](third_party/ANTfrastructure/docs/riscv64-cross-test-lanes.md) |
| ONNX Runtime's one source and the G6 census | [onnxruntime-single-source](third_party/ANTfrastructure/docs/onnxruntime-single-source.md) |
| Container I/O, sccache, job counts and memory | [container performance](third_party/ANTfrastructure/docs/windows-container-build-performance.md), [build resources](third_party/ANTfrastructure/docs/windows-build-resources.md), [parallelism](third_party/ANTfrastructure/docs/build-parallelism-memory-tuning.md) |
| clang-format, clang-tidy, gersemi and the gates | [code-quality-tooling](third_party/ANTfrastructure/docs/code-quality-tooling.md) |
| Branches, CI rounds, releases | [branch-and-release-strategy](third_party/ANTfrastructure/docs/branch-and-release-strategy.md) |
| Dependency upgrades | [dependency-updates](third_party/ANTfrastructure/docs/dependency-updates.md) |

- `scripts/` holds wrappers: change behaviour in the hub driver ([`ci.md` § The wrappers](docs/source/ci.md#the-wrappers)).
- `scripts/windows/Resolve-BuildModule.ps1` and `scripts/linux/lib/antfrastructure.sh` are copies of hub templates: change the template, then copy it.
- Launch the Windows scripts with `pwsh`, never `powershell`: every hub module needs PowerShell 7.
- Push a hub change a workflow needs before the consumer change: workflows use the hub's actions at `@develop`.

## 3. Critical invariant: submodule pins

Builds are supported only against the recorded submodule gitlinks.
`git submodule update --checkout --recursive` restores every pin. If you want a drifted submodule,
update the gitlink and fix the fallout in the same change. `lint-gates.yml` checks the pins, not
the couplings below.

- The hub's `FamilyDependencies.cmake` pins Abseil; keep it at or above the `absl_TAG` of
  `third_party/FUZZTEST/cmake/BuildDependencies.cmake`. The hub's declaration wins, and an older Abseil lacks
  `absl::random_mocking_access`, which FuzzTest links. `KataglyphisFuzzTest.cmake` fails the configure below it.
- Move a FetchContent URL and its `URL_HASH SHA256=` together by hand; Renovate skips hashed archives.
  A stale hash fails configure with `does not match expected value`.
- Bump the hub's clang-cl `-fms-compatibility-version` pin with the image's VC Tools.
- Initialise submodules with `--recursive`: the docs theme comes from the hub's nested DocumANTation.
- A ModelANT contract bump keeps the preprocessing and decode replays. Never regenerate expected tensors or boxes from the code under test.

## 4. Pitfalls specific to this project

Each rule's why: [`engineering_notes.md`](docs/source/engineering_notes.md), unless another page is named.

- Pass GStreamer bytes through `preprocess_frame` and `detect_frame`; never reinterpret them as floats ([inference](docs/source/inference_preprocessing.rst)).
- Map raw rows to boxes only with `decode_detections` or `decode_objects`. Never cut, sort or filter outside them.
- The engine returns dense FLOAT outputs; check kind, type, shape and pointer before a copy.
- Append new error enum values, and export them in the Python bindings.
- Keep asynchronous errors observable: `last_error()`, `set_error_callback`, `has_ended()`, `stream_error()`.
- The C API (`Src/kataglyphis_c_api.h`, `kataglyphis_export.h`) is the ABI. Append to `kataglyphis_text_options`, guard by `struct_size`, update the `Test/compile` asserts ([text generation](docs/source/text_generation.rst)).
- Note every C ABI change in the changelog. A change adds a file to `changelog.d/` and leaves `CHANGELOG.md` alone ([how](third_party/ANTfrastructure/docs/changelog-entries.md)).
- A missing execution provider is `ProviderUnavailable`, never a silent CPU session.
- OxidANT's `crates/ort` registers the plugin modules by the hub's policy. Never register one from `Src/`.
- Call `name_linked_runtime()` before Rust loads ONNX Runtime.
- Edit the COCO names in the hub. Quote every pipeline path with `quote_pipeline_value`.
- Log from `Src/` through `kataglyphis::log`; never `g_print`, `printf` or `std::cout`.
- ONNX Runtime is required and must be the family's chain build; never add a fallback or a download hint.
- Rust is in every build; never add a switch or a Rust-less preset.
- Never write a feature twice. [Text generation](docs/source/text_generation.rst), the
  [detector's maths](docs/source/inference_preprocessing.rst) and the [ONNX Runtime session](docs/source/execution_providers.rst)
  are OxidANT's; `Src/` only adapts them.
- Treat `.ixx` files as C++ sources in every tool that globs sources.
- Keep `nlohmann_json_modules` and `tomlplusplus_modules` PIC.
- Use the compiler's own LLVM tools, such as the `clang-tidy.exe` beside `CMAKE_CXX_COMPILER`.
- Static analysis never rewrites: no `-fix`.
- A product warning is an error. Never raise a row in `scripts/linux/warning-census.txt`; lower a fixed one in the same commit ([CI](docs/source/ci.md#gates-in-the-chain)).
- Never lower a coverage floor or drop a hardening check to pass.
- Re-record `perf/cachegrind-baseline.json` with `perf-cachegrind.py --summarize` over five CI records or more; never by hand.
- Add a mutation recipe with every new gate. A decode or preprocessing rule gets its recipe in OxidANT.
- On Linux no test may skip, and UBSan is fatal. Windows allows only the manifest's `allowed_skips`.
- Re-record `Test/golden/two_cats_cpu.json` with the demo, never by hand.
- Tests generate their ONNX models; keep the `*.onnx` line in `.gitignore`.
- A GStreamer test skips only for a missing element; add a new element to `Copy-ImageGStreamerTestPlugins`.
- Every ctest run refuses an empty tree (`--no-tests=error`, `CTEST_NO_TESTS_ACTION=error`).
- The Python module runs without the GIL. A new bound class with mutable state needs a lock, like `OnnxInferenceEngine`.
- After a binding change, copy the wheel's stub over `_core.pyi`.
- Never add a ty ignore or a rule override to pass Python static analysis.
- Name a new shipped dependency in `packaging/third-party/components.json`; never relax the notices gate ([licenses](docs/source/third_party_licenses.rst)).
- A new pipeline element goes into `locate_elements()`, `_gst_plugins` in `cmake/CPackOptions.cmake` and `Get-ImageGStreamerPackagePlugins`.
- Never set `GST_REGISTRY_FORK=no` for a package with plugins.
- Stage Windows media DLLs only through `Copy-BuildMediaRuntime`; never add a second copier.
- The Linux GPU check covers the DEB, tarball and AppImage. No GPU package ships without its receipts.
- Track no model and no LFS; models come through the locks in `models/`. `images/Engine_logo.bmp` is the one binary.
- Refactor a PowerShell function over the lint job's limits; never raise a limit ([development workflow](docs/source/development_workflow.rst)).

## 5. Build, run, test

"CI image" means `bash scripts/linux/run-in-container.sh <command>` ([sccache](third_party/ANTfrastructure/docs/sccache-standard.md)).

| Task | Command | Runs in |
| --- | --- | --- |
| Configure and build | `cmake --preset linux-debug-clang && cmake --build --preset linux-debug-clang` | CI image |
| Fetch the golden model | `python3 -I third_party/ANTfrastructure/linux/scripts/lib/fetch-data-lock.py --lock models/models.lock` | CI image |
| Test | `ctest --test-dir build --no-tests=error --output-on-failure` | CI image |
| One part of the CI chain | `bash scripts/linux/ci-run-all.sh --part build-test` | CI image |
| Browser demo | `bash scripts/linux/web-demo-site.sh develop build-web/develop` | CI image, amd64 |
| Lint gates | `bash scripts/linux/run-lint-gates.sh` | CI image |
| Quality report | `bash scripts/linux/quality-report.sh --compare previous-develop` | host |
| Dependency report | `bash scripts/linux/renovate-local.sh` | host |
| Windows build | `pwsh -NoProfile -File .\scripts\windows\Invoke-ContainerBuild.ps1` | Windows host |
| Windows host run | `pwsh -NoProfile -File .\scripts\windows\Start-Windows.ps1 -Config Debug` | Windows host |

- Hooks, once per clone:
  `git config core.hooksPath "$(git rev-parse --show-toplevel)/third_party/ANTfrastructure/shared/linux/templates/git-hooks"`.
- Run `.pre-commit-config.yaml` by hand; pre-commit cannot install beside `core.hooksPath`.
- Fix a regressed quality verdict on `develop`, or record it in `BACKLOG.md`, before feature work.
- Run `quality-report.sh --perf-host` as a `systemd-run --user` unit; it refuses a busy host.
- The version is `project()`'s `VERSION` in `CMakeLists.txt`, the one source.
- A PR or push runs the gates and GCC's `build-test`; `nightly.yml` the rest. `[ci windows]`, `[ci arm64]`,
  `[ci riscv64]` or `[ci all]` add lanes. `main` releases.

Programs: `AccelerANTgine_cli` and `AccelerANTgine_demo`. Workflows, each described in
[`ci.md`](docs/source/ci.md): `linux-x64.yml`, `linux-arm64.yml`, `reusable-linux.yml`,
`linux-riscv64.yml`, `windows-x64.yml`, `windows-pgo.yml`, `windows-arm64-cross.yml`, `lint-gates.yml`,
`on-request.yml`, `nightly.yml`, `release.yml`,
`codeql.yml`, `mutations.yml`, `cxx-mutations.yml`, `fuzz.yml`, `docs-linkcheck.yml`, `retry-disk-refusal.yml`,
`code-quality-report.yml`, `security-audit.yml`, `python-refactor.yml`,
`linux-gpu-candidate.yml`, `windows-gpu-candidates.yml`, `gpu-receipt.yml`, `web-demo.yml`.

## 6. Docs owned by this repo

`run-lint-gates.sh` holds this file to the tree: fix a finding by naming the thing.
Update the docs in the same PR as the behaviour.

| Page | Topic |
| --- | --- |
| [`README.md`](README.md) | The front page and the wheels' long description: absolute links only |
| [`getting_started.rst`](docs/source/getting_started.rst) | Install, presets, providers, Rust, Python, the docs build |
| [`overview.rst`](docs/source/overview.rst) | Features, layout, dependencies; [support matrix](docs/source/support-matrix.md) |
| [`inference_preprocessing.rst`](docs/source/inference_preprocessing.rst) | Frame and model contracts, errors |
| [`text_generation.rst`](docs/source/text_generation.rst) | Language models on ONNX Runtime GenAI |
| [`webassembly.rst`](docs/source/webassembly.rst) | The browser demo, its two sites, C++ and Rust as WebAssembly |
| [`development_workflow.rst`](docs/source/development_workflow.rst) | Suites, profiling, static analysis |
| [`windows_workflow.rst`](docs/source/windows_workflow.rst) | The Windows container build and host run |
| [`ci.md`](docs/source/ci.md) | Workflows, the Linux chain, the gates |
| [`engineering_notes.md`](docs/source/engineering_notes.md) | The why behind § 4 |
| [`third_party_licenses.rst`](docs/source/third_party_licenses.rst) | The notices in every package |

`graphviz_files.rst` is regenerated by every `ci-docs.sh`; never edit it by hand.
`docs/packaging/WelcomeFile.txt` is the CPack welcome page.
