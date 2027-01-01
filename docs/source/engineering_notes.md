# Engineering notes

What is true only in this repository, and why. The one-line rules are in
[`AGENTS.md` § 4](https://github.com/Kataglyphis/AccelerANTgine/blob/develop/AGENTS.md#4-pitfalls-specific-to-this-project);
this page holds the detail behind them.

## Detection

`decode_detections` maps raw rows to boxes and cuts them to the frame. `FrameMapping`
carries the frame's size beside the scale and padding. `preprocess_frame` and `detect` fill it, and a
mapping with a zero size is `InvalidInputShape`. It never suppresses corner rows. The two raw layouts are
suppressed first and cut after. `post_process` calls `decode_objects`, which then leaves one box per object.
ModelANT's decode cases describe the step before, so they replay through `decode_detections`.

`VideoDetectorPipeline` records `last_error()` and calls the callback of `set_error_callback` for failed
frames. `start()` resets the stored error; a successful frame does not erase it. Without a callback the
pipeline logs a changed error to stderr. A stream that ends or breaks fires no callback. `has_ended()` and
`stream_error()` report it, from the bus sync handler that is the bus's only reader.

The golden test matches ModelANT's lossless `two_cats.png` against `Test/golden/two_cats_cpu.json`, a file
the demo's `--detector-image` wrote. `ci-build-and-test.sh` fetches `models/models.lock` before ctest on the
native Linux Debug lanes, and a missing model fails. A channel-swapped `preprocess_frame` drops a cat and
fails it.

The C API's `kataglyphis_add` reaches an embedder through the header or through `import kataglyphis.c_api;`,
beside the text generator. `quote_pipeline_value` (`gstreamer_pipeline.ixx`) wraps
each source, device and model value. The description functions beside each `create_*` builder let a test see
the text a `" ! "` path produces, on a host without the elements.

Every non-CPU provider request checks `provider_available()` first. A listed CPU provider that fails to
register, such as DNNL without `libdnnl.so.3`, is `ProviderUnavailable` too, with ORT's reason in
`provider_error()`.

## The plugin providers: CUDA and MIGraphX

The hub's `ort_plugin_eps.hpp` holds each plugin's names and the path and registration policy.
OxidANT's `crates/ort` holds the same rules in Rust and carries them out; `Src/onnx_inference_engine.cpp` adapts it.
`Src/linked_runtime.hpp` first names the ONNX Runtime that this library links. Without the name, OxidANT searches for one
and can load a second copy, whose environment knows none of the first one's plugins.

- CUDA's module is ONNX Runtime's own `libonnxruntime_providers_cuda.so` or `onnxruntime_providers_cuda.dll`. No
  variable names a place for it: it lies beside the loaded ONNX Runtime file. The NVIDIA images build it without
  `GetProvider`, so `SessionOptionsAppendExecutionProvider_CUDA` fails with it. Never go back to that call.
- AMD's module is `$ORT_AMDGPU_EP_ROOT/lib/libmigraphx-ep.so` when that variable is not empty. A root without
  it is an error, never a fallback. With the variable empty it is beside the loaded ONNX Runtime file,
  resolved through links such as `/opt/opencv5/lib`, where a package carries it. Every image but
  `:latest-rocm` sets the variable to nothing, so test the value, never whether it is set.
- AMD's module takes the name `MIGraphX` as its own, so devices, sessions and ONNX Runtime profiles say
  `MIGraphX`, no longer `MIGraphXExecutionProvider`. CUDA's stays `CUDAExecutionProvider`.
- A registration ends with the process's last environment. OxidANT keeps one reference for good after the
  first one, and that reference owns the one `PluginRegistry`. A name another library of the process registered
  first is used as it is (`reuse_existing`). One loaded ONNX Runtime has one environment for all of them, and it
  refuses a name a second time.
- AMD's plugin fails on an option it does not list (`migraphx_mem_limit` is gone). It also fails on an `ep.*`
  entry that a failed by-name append leaves behind.
- CUDA's plugin lists the cards in the system's order, which need not be CUDA's. The hub's registry therefore
  takes the device whose `cuda_device_id` is the requested index.
- `GetAvailableProviders` never lists AMD's plugin, and it lists CUDA's even without the module.
  `provider_available()` answers with the module on disk, which says nothing about a card. A missing module, a
  failed registration and a device that is not offered are each `ProviderUnavailable`, with what was looked for
  in `provider_error()`.
- `Test/common/plugin_ep_stub.cpp` stands in for CUDA's and AMD's module. It proves the engine's calls against the real
  ONNX Runtime on every Linux lane and nothing about a card. CUDA's tests start the program anew with a copy of
  the runtime that has the stand-in beside it, the only place the module is looked for.
- Package checks unset `ORT_AMDGPU_EP_ROOT`, since inside the rocm image they would otherwise load the
  image's module. On a clean host `check-clean-host-inference.sh` requires a GPU package's own device to fail
  on the packaged module.

## ONNX Runtime's one source

`cmake/SystemLibDependencies.cmake` searches exactly one prefix: `-DONNXRUNTIME_ROOT`, else the image's
`ONNX_ROOT` on Windows or `/usr/local/lib/onnxruntime-cpu` on Linux. It refuses a runtime library that does
not embed the chain's ORT source root, so a host without the image's ORT fails at configure time. What ships
goes through the hub's G6 census, through `Assert-ChainOrtTree` in `WindowsOrtPayload.Common`:

- every `bin\` the Windows lane stages (the hub's `Copy-MediaRuntimeBundle`);
- the release install tree the NSIS, WiX and ZIP installers pack. The same CMake file installs the proven
  `onnxruntime.dll` and its companions into `bin\`, and the lane proves a `cmake --install` of it before
  `--target package`;
- the MSIX payload;
- the Python package (`Build-PythonBindings.ps1`, the chain layout only), staged with
  `Copy-ChainOrtBeside -All`.

The census wants every ORT binary to be the image's chain build, byte for byte, with `onnxruntime.dll`
beside the exe or in the package's `_libs`. It allows no ORT-family DLL that the chain ORT or GenAI install
has not got. `Build-PythonBindings.ps1` stops, naming the hub commit, while the pinned hub predates that module.

## Static analysis

clang-tidy runs without `-fix` on Linux and in `Build-Windows.ps1` and writes
`logs/code-quality/clang-tidy.txt`, the quality report's clang-tidy metric.
`run-static-analysis-format.sh` ends with `git diff --exit-code -- Src Test` on both compilers, so run it on a
clean worktree. The format checks, clang-tidy, IWYU and scan-build are the hub's `code_quality_gate_*`
([whole gates](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/cpp-and-python-tooling.md#whole-gates-for-a-project)),
which BeschleunigerBallett runs too. scan-build analyses the library in a fresh `build-scan-build/`.

A GCC-generated `compile_commands.json` carries C++ module flags clang-tidy cannot parse. Re-enabling
clang-tidy for GCC produces a wall of parse errors, not findings.

## LLVM tools

On Linux the image's `clang-tidy`, `llvm-profdata`, `llvm-cov` and the rest on PATH are clang's own LLVM.
`ci-coverage.sh` and `run-static-analysis-format.sh` therefore call them by bare name. An older image put
Ubuntu's LLVM 21 there. It refused clang 23's raw profile format 11 (`no profile can be merged`) and its
module PCMs (`module file … uses a newer format that cannot be read`). Should either message come back, it
is an image regression, not something to work around here.

The Linux format gate in `run-static-analysis-format.sh` fails on any `clang-format` but the pinned
release, because releases format differently. The image's bare `clang` and `clang++` select its GCC 16.2 by
themselves, so nothing here injects `--gcc-toolchain`. The cxx crate's `cc` build passes
`--target=<native triple>`, which loads the same config file.

Windows has the same trap with a different pair. The image compiles with its patched LLVM
(`C:/llvm-patched/bin/clang-cl.exe`), so the `clang-tidy` on PATH is scoop's. It refuses the BMIs with
`module file … built from a different branch () than the compiler`. The clang-tidy step of
`Build-Windows.ps1` reads `CMAKE_CXX_COMPILER` from the build's `CMakeCache.txt` and uses the
`clang-tidy.exe` beside it. That one reads clang-cl C++23 BMIs, so the step sets `ModuleImportPattern` to
`'(?!)'` and analyses every `Src/` TU, module importers included. A compiler with no sibling tidy keeps the
broad BMI skip, because the PATH tidy cannot read them.

`Src/toml_config.cpp` compiles without LTO under clang-cl. toml++ 3.5.3 uses `FE_DFL_ENV`, which Windows
defines as the `__declspec(selectany)` constant `_Fenv1`. Clang 23.1.7 gives a file that imports such a
constant from a module a declaration inside a COMDAT, and `lld-link` stops with `Declaration may not be in a
Comdat! ptr @_Fenv1`. A second file with `import tomlplusplus;` needs the same flag. Try without it after
each LLVM update.

## Module targets and PIC

`nlohmann_json_modules` and `tomlplusplus_modules` (`third_party/CMakeLists.txt`) are static libraries
linked into the SHARED `libAccelerANTgine`. GCC writes the TLS model of a template instantiated inside a
module into the CMI. Built without `-fPIC`, `json.cppm` gives the `static thread_local` of
`basic_json<>::nesting_depth()` local-exec, and every `-fPIC` importer inherits it. x86-64 then fails the
link with `R_X86_64_TPOFF32 … local-exec is incompatible with -shared`. aarch64 links `R_AARCH64_TLSLE_*`
into the `.so` without a word. clang is not affected.

## Coverage

`myproject_ENABLE_COVERAGE` defaults OFF, so `linux-debug-clang` sets it ON, and so does
`linux-debug-GNU` for gcovr. `linux-debug-tsan-clang` does not inherit `kataglyphis-coverage` and stays
uninstrumented. `gtest_discover_tests` runs every test case as its own process. `ci-build-and-test.sh`
therefore points `LLVM_PROFILE_FILE` at `<build>/profraw/%p.profraw`, emptied first, for the ctest and fuzz
runs. `ci-coverage.sh` merges every file there into one indexed profile before the hub's
`coverage_llvm_report`, which takes one profile path and one object. The object is
`libAccelerANTgine.so` in `lib/`, where `Src/` lives. A test executable's own mapping holds only `Test/`, which the
ignore regex drops. The demo is the `AccelerANTgine_demo` program, outside the library's figure.

## Test models and skips

`Test/common/kataglyphis_test_support.h` hand-encodes a ModelProto (IR 8, opset 13): Relu, Add, Relu plus
Neg, and a Reshape from `images[1,3,H,W]` to `output[1,rows,values]`. With the Reshape a test writes the raw
detector output as the input image, so the YOLO decoder runs end to end without any model file. Nothing is
staged for the Windows arm64 run job. The shipped `resources/configs/inference_config.toml` is compiled into
the suites (`kataglyphis_embed_text_file`) for the same reason.

`kataglyphis_use_tiny_genai_model` in `Test/cmake/CommonTestBuild.cmake` runs the hub's
`tiny-genai-model.py` at configure time, so a hub pin without it fails the configure. The tests read the
generator's `fixture.json` rather than retyping its tokens. The library loads GenAI at run time and never
links it. A lane without the chain GenAI fails `initialize` with `LibraryUnavailable`. A JSON-schema test
asserts the output on Linux and on Windows, whose chain builds GenAI with llguidance; it never skips. The
real-model contract (`Test/contract/`, `Test/python/contract_text_generation.py`) needs
`resources/models/llm.lock` fetched, and CI sets `KATAGLYPHIS_REQUIRE_MODEL=1` so CMake fails without it.

`KATAGLYPHIS_REQUIRE_GSTREAMER_ELEMENTS` probes through the library and names the missing element in its
`GTEST_SKIP`. GStreamer looks for plugins in the directory of `gstreamer-1.0-0.dll`, minus a trailing
`bin`, plus `lib\gstreamer-1.0`. That DLL sits in `build-*\bin`, so `Copy-ImageGStreamerTestPlugins` copies
coreelements, app, videotestsrc, videoconvertscale, playback and webrtc from the image into
`build-*\lib\gstreamer-1.0` for the Debug and Profile trees. The staged Release suites
(`dist\windows-<arch>-tests`, a flat directory) get them in their own `lib\gstreamer-1.0`, with the plugins'
imports beside the suites. The WebRTC tests need `webrtcsink` (gst-plugins-rs), which only the Linux image
has.

ctest counts a gtest `[  SKIPPED ]` as passed in its "100% tests passed" line. `ci-build-and-test.sh` thus
fails the lane on any `<skipped>` in its JUnit file and names the tests: the image carries every element, so
a skip there means one went missing. `ci-run-all.sh` then runs the hub's `verify-test-reports.py --no-skips` over every report of
the leg (`ci_junit_reports`). That is ctest, and on clang also the TSan ctest and all four pytest reports,
the wheel tests and the text contract per ABI. A skipped, not-run or missing report fails. On Windows the
staged manifest lists the six `webrtcsink` tests and the bundled scanner case as the commit suite's
`allowed_skips`. The compile and fuzz suites allow none, and a skip off the list or a listed test that runs
fails the lane. The Debug presets build UBSan recoverable, so the same script exports
`UBSAN_OPTIONS=halt_on_error=1`.

## Sanitizers

On clang-cl the fuzz suite is built without ASan and keeps UBSan as traps (`-fsanitize-trap=undefined`).
/MD has no UBSan runtime without ASan, and arm64's LLVM ships no standalone one. absl's swisstable layout
depends on ASan alone (`ABSL_SWISSTABLE_ENABLE_GENERATIONS`), and clang-cl applies ASan only through
`myproject_options`. absl and FuzzTest were therefore not instrumented there while the suite was. The
suite's absl COMDATs then won over absl's own and crashed a static initialiser (`FLAGS_nofuzz`). Linux keeps
ASan on the suite, because there `-fsanitize=address` is global and absl is instrumented too. Importing the
ASan-built module BMIs from the unsanitized suite compiles, since clang treats sanitizer differences as
compatible.

GLib, GStreamer and ONNX Runtime hand memory between threads through futex locks TSan cannot see.
`ci-build-and-test.sh` therefore sets `TSAN_OPTIONS=ignore_noninstrumented_modules=1` for the TSan ctest;
our code is instrumented and still reports. `GStreamerPipeline` takes its callback mutex after every NULL
state change, which makes the ordering GLib's thread join provides visible to TSan. Without `--privileged`
TSan dies at start (`unable to disable ASLR`); the CI container has it.

## Windows test runs

clang-cl registers each suite as one ctest test through the hub's `add_test` fallback
(`GTestDiscovery.cmake`). It prepends the suite's folder, `bin\`, `lib\` and the compiler's directory to `PATH`
through `ENVIRONMENT_MODIFICATION`; a plain `ENVIRONMENT "PATH=a;b"` is a CMake list that ctest split at its
semicolons, and the suites died with `0xc0000135`. `Build-Windows.ps1` runs the Profile benchmarks with `bin\` on
`PATH` for the same reason.

On the runner host `PATH` is not enough for ONNX Runtime. The loader looks in System32 before `PATH`, and a
desktop Windows has Windows ML's `onnxruntime.dll` 1.17 there. Every ORT test then died with
`requested API version [30] is not available`. The Debug and Profile trees therefore also get the chain ORT
beside the suites at the build root (`Copy-ChainOrtBeside`), as the staged Release suites already have it.

The Windows image has no gst-plugins-rs, so neither `webrtcsink` nor `gst-webrtc-signalling-server`, and
the runner host has neither. Linux covers the WebRTC path: `ci-profile-bench.sh` streams the CLI against the
image's signalling server, and the commit suite starts a stream against a refusing one.

The Windows entry points: `Invoke-ContainerBuild.ps1` and `Invoke-ContainerPythonBindings.ps1` forward their
arguments to `Invoke-ContainerLane.ps1`. It runs their `Build-*.ps1` in the hub's Windows image through the
hub's `Invoke-RepoContainerBuild.ps1`, which owns the plumbing. The default is a tar-pipe into a reusable
per-lane build container at `C:\ws`; `-UseBindMount` opts into a bind mount, `-FreshContainer` resets, and
`-WhatIf` prints the in-container command without building. Build output goes to the console and `logs/`.
Mounting over an image directory fails at CreateComputeSystem on host and image OS-build skew. `Build-Windows.ps1` exits 1 on an error outside every build step.
`scripts/windows/modules/` holds `Accelerant.BuildHooks`, the hooks `Build-Windows.ps1` gives the hub's driver.
`Test-WindowsGpuCleanHost.ps1` loads hub modules, so it needs the submodule its workflow steps already check out.

## Profiling

The image has perf, but CI records nothing. The lane runs as the image's uid 1001, which has no capabilities
even under `--privileged` (`CapEff` 0), and the GitHub runners set `perf_event_paranoid` to 4. The probe
therefore exits 255 on every Linux leg. A host at paranoid 2, such as WSL2's kernel, records unprivileged. A
CI perf profile needs root or `CAP_PERFMON` in the container, or a lower `perf_event_paranoid` on the runner.

The script probes `perf record` with the same options around `true`. Where that fails it warns with perf's
own message and records nothing. It still runs the workload for a `--smoke-seconds` window (10 s) without a
recorder, so a workload that stops streaming early fails the lane either way, then runs the benchmark suite.
Where the probe passes, everything but the window-closing exit 124 stays fatal.

The workload, `bin/AccelerANTgine --webrtc --source test`, is a WebRTC producer. With no signalling server on
its URI it gets `Connection refused`, breaks its loop on `StreamState::Error` and returns 0 about 200 ms in.
So unless `--profile-args` names its own `--server`, the script starts the image's
`gst-webrtc-signalling-server` on `127.0.0.1:18443` for the window and points the CLI at it. The port is
`--signalling-port`, and not the CLI's default 8443, which a dev box's own producer holds. With no consumer
attached the producer mostly idles, so the window holds a few hundred samples, not a hot loop.

## Python bindings

`nanobind_add_module(... FREE_THREADED ...)` marks the module `Py_MOD_GIL_NOT_USED`; against a GIL Python
nanobind ignores the flag. On Linux `ci-python-bindings.sh` ships a `cp3XY` and a `cp3XYt` wheel for the
hub's `PYTHON_VERSION`. The hub's `free-threaded-wheel.py prove` fails the lane when the second re-enables
the GIL. `Test/python/test_threading.py` crashes without the locks, on the GIL wheel too, because the runs
release the GIL.

The locks: `OnnxInferenceEngine` and `YoloDetector` each hold a `std::shared_mutex`. Runs share it and
`initialize` takes it alone. Every bound field takes `nb::lock_self()`. Binding code copies its Python
arguments before it releases the GIL.

`Bindings/python/kataglyphis_inference/_core.pyi` is the stub nanobind's stubgen writes into the build tree,
so ty resolves `._core` without a build. `ci-python-bindings.sh` runs `scripts/linux/check-python-stub.py` on
both wheels and fails on any byte of difference. `Bindings/python/stubgen-patterns.txt` adds `__version__`,
which stubgen skips. The check does not see Windows-built stubs or a build without ONNX Runtime.

The hub hands ty its quality environment (`pytest`) and the pinned docs theme (`docs/source/conf.py`).

## Packages

`cmake/ThirdPartyNotices.cmake` runs `third_party/ANTfrastructure/linux/scripts/06-packaging/third_party_notices_tree.py` as the last install step:
Linux after the ELF closure, Windows only when `KATAGLYPHIS_PACKAGE_DLL_DIR` is set, the wheel for its
`python_bindings` component. A Linux library a Debian package owns is listed with its `copyright` file,
searched in the closure's order with the compiler's runtime directory first. Everything else needs an
inventory entry, and the first match wins. Rust crates come from the hub's `stage-cargo-licenses.py`
offline, by OxidANT's `third_party/OxidANT/packaging/cargo-license-policy.json`, so a review of a new crate
belongs there and arrives with the submodule pin. Linux ONNX Runtime texts go through
`stage_ort_texts.py`: the chain build's `licenses/` once the image carries it, until then the same-version
chain wheel with a `WARN`, never a PyPI wheel. AMD's plugin module brings the image's whole `licenses/` tree
and `provenance.txt`. That is the inventory's `tree` text, read from the plugin root `CPackOptions.cmake`
names with `accelerantgine_add_notice_text_root`.

The Linux packages carry the image's own GStreamer, by the mechanism of the hub's
[`linux-build-basics.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/linux-build-basics.md#gstreamer-loads-from-the-package-alone).
`cmake/CPackOptions.cmake` names the plugins the pipelines and `webrtcsink` load, and the hub's
`gstreamer-bundle.sh` copies them into `gstreamer-1.0` under `lib/accelerantgine` while a package is made. The configure
only checks that the image has them, because a pull request makes no package. openh264 and libcamerasrc join when the
image has them. NSS's softokn and freebl sit beside `libnss3`, and packing stops when one is missing. The
installed launchers unset the host's GStreamer variables (`UNSET_ENV`). The `.deb` depends on glibc and EGL alone, which the arm64
libcamera plugin links. `Src/bundled_gstreamer.cpp` sets the environment at load. It looks beside the
library (embedded) and in `accelerantgine/` under it (this package, whose `libAccelerANTgine.so` sits in
`lib/`). `AccelerANTgine --gst_check` prints each element's plugin file and fails on a missing one, or in a
package on one loaded from outside it. The clean-host jobs run it on a bare Ubuntu. As a subproject, none of
this installs.

An in-process scan of a fresh registry can register webrtcsink before its encoders, and the stream then dies
with `No codec available` on a filesystem that lists that plugin first. Linux installs the image's scanner
under `lib/accelerantgine` with a `bundle-loader.sh` launcher in `libexec/`. Windows puts it beside the DLLs
in the GPU packages, the only ones with plugins. The library names it in `GST_PLUGIN_SCANNER` and keeps the
fork off only where no scanner travels: test trees and an embedding bundle. GStreamer falls back silently on
a broken scanner, so `--gst_check` fails on its `External plugin loader failed` warning.
`check-package-fresh-registry.sh` streams each finished Linux package in that worst order, on both loaders.

## Repository content

`images/Engine_logo.bmp` (117 KiB, the family's ant) is the NSIS installer header image
(`cmake/CPackOptions.cmake`), which CPack reads as a literal path at package time. It stays, and no LFS is
introduced. `resources/configs/inference_config.toml`, which the demo compiles in, names
`deim_dfine_n_coco.onnx` (Apache-2.0) from [ModelANT](https://github.com/Kataglyphis/ModelANT)'s
release. `models/models.lock` pins it and its license and notice by SHA-256, and the hub's
`fetch-data-lock.py` fetches them; no other fetcher exists here. No `Test/` suite loads it. `.gitignore`
carries `*.onnx` with no exception, everything in `models/` but the README and the lock, and `*.bmp` with
the logo re-included. The hub's large-files gate (`--ratchets`) fails any tracked data file over 500 KiB;
no `large-files.allow` exists, so none is frozen.

The docs theme comes from DocumANTation, through the hub. A docs venv whose install stops at
`error: Distribution not found at: file:///…/sphinx-kataglyphis-theme` means the nested submodule was not
initialised recursively. `uv sync --locked --only-group docs` resolves the source path relative to the
project root, and the docs group needs Python 3.14 or newer. `conf.py` adds only this project's settings to
`setup_theme()`: graphviz, inheritance diagrams, breathe and exhale when Doxygen's XML exists, the version
from `CMakeLists.txt`, and an `include-read` hook. That hook points exhale's two tree views at the ids
docutils gives its labels (lowercase, no dots).

Renovate: the default run checks every direct `.gitmodules` entry against its remote default branch.
`--apply` initializes missing direct checkouts and moves their gitlinks to those exact tips, even when
`branch =` names another line. FUZZTEST tracks `main` too: its `release_2026-06-29` line lacks the empty
byte-vector fix, and the Renovate App follows `branch =`. The
wrapper initializes an absent hub submodule only for a real `--apply`; report and dry-run need it checked
out already. The CMake pins come from the hub preset's `custom.regex` managers and are detected by the
default run. This repo has no `.github/dependabot.yml`.
`--managers pep621` checks only the `pyproject.toml` pins, and `--managers custom.regex` only the CMake
pins in `third_party/CMakeLists.txt`. `--apply --dry-run` prints the plan; `--apply` moves gitlinks,
manifests and their locks. Moving FUZZTEST's gitlink may raise the abseil pin's floor.
