# Backlog

Entries use the agentic loop's checkbox markers, `- [ ]`, `- [b]` and `- [x]`
([`windows-agentic-loop.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/windows-agentic-loop.md#prerequisites)
says what each means). Effort S/M/L, impact ★ … ★★★.

## Open

- [b] **The browser build has no finished run and no CI lane** (S, ★★; blocked on a newer `:latest`). The image of
  2026-11-26 has a schema 2 ONNX Runtime Web receipt, and the hub's `stage-ort-web.py` wants schema 3, so
  `scripts/linux/ci-web.sh` stops at `ORT-WEB-STAGE FAIL`. The golden test passed on a site staged by hand.
  Left, once the image is newer: a green `ci-web.sh`, a workflow that runs it, and a try with a real camera.

- [ ] **The browser build infers on the CPU alone** (M, ★★). It reaches 2 to 5 frames/s
  ([measured](docs/source/webassembly.rst)). `ci-web.sh` already stages the WebGPU builds; `Web/app.mjs` must pick
  one where the browser has an adapter, and `Web/detector.mjs` must ask for that provider.

- [ ] **LAI-A4: a GStreamer audio appsink and Whisper captions** (L, ★★). Captions as `textoverlay`
  and WebRTC data, from the hub's language-AI milestone 3 (`docs/language-ai.md`).

- [ ] **No finished Windows GPU package has streamed on a fresh registry** (S, ★★). Linux is done: every tarball, DEB and
  AppImage streams with `libgstrswebrtc.so` listed first (`check-package-fresh-registry.sh`). The Windows GPU ZIP, MSI and
  MSIX carry `gst-plugin-scanner.exe`: `windows-gpu-candidates.yml` run 41738334240 built them and `Test-WindowsGpuPackages.ps1`
  checked the bytes. Left: one of those packages must stream on that forced order; `scripts/windows` has no such check yet.

- [b] **DNNL cannot run in `:latest`** (S, ★★; blocked on the hub image, CON191). The chain ORT
  lists `DnnlExecutionProvider` on amd64, but `libonnxruntime_providers_dnnl.so` needs
  `libdnnl.so.3`, which the image does not ship (its RUNPATH names the build directory), so
  `ExecutionProvider::Dnnl` is `ProviderUnavailable` there; arm64 does not build it. Second
  trap: a process that resolves `libonnxruntime.so.1` through `/opt/opencv5/lib` makes ORT look
  for every provider library in that directory. `Golden.DnnlMatchesCpuOrIsProviderUnavailable`
  and `OnnxEngine.DnnlRunsOnlyWhenItsLibraryLoads` switch to the CPU-parity branch on their own
  once `libdnnl.so.3` loads.

- [ ] **A sporadic segfault in the CLI's WebRTC workload** (M, ★★). On 2026-10-15 the Linux
  arm64 gcc job (release, LTO) of a82d9bf, run 38672470256 attempt 1, died in
  `scripts/linux/ci-profile-bench.sh`: `bin/AccelerANTgine` streaming `videotestsrc ! … !
  webrtcsink` to the local signalling server ended in SIGSEGV (exit 139); attempt 2 of the
  same commit passed, and the commit only moved `inference_demo.cpp` out of the library.
  `Cli.StreamStatusTellsAFailureFromAStop` now runs a healthy stream against a real signalling server under Debug ASan,
  on x64 clang for 5 s with no viewer; that is not the job that crashed.

  Crash capture is already wired: `scripts/linux/ci-profile-bench.sh`'s `capture_crash`
  records the status, core and rerun backtrace; `reusable-linux.yml` uploads the evidence on failure.
  Remaining: analyze a stack from a real workload crash.
  Attempts: 2026-11-03, 120 runs without a crash (x64; 60 Debug ASan, 60 `linux-profile-GNU`; 8 s each, no viewer).

- [ ] **The Python bindings build and test on Linux x64 and arm64 only** (M, ★★). Owner goal
  2026-10-01: every test on every arch, on the pinned CPython once with the GIL and once
  free-threaded. `ci-python-bindings.sh` builds both wheels, installs each and runs
  `Test/python`, but only `ci-run-all.sh` calls it, on the clang rows of `linux-x64.yml`
  and `linux-arm64.yml`. Missing:
  1. Windows x64 and arm64: no workflow calls `Build-PythonBindings.ps1` (or
     `Invoke-ContainerPythonBindings.ps1`); it builds the GIL package only and runs no test.
  2. riscv64: `ci-riscv64-test.sh` cross-builds and runs the C++ suites alone; no wheel is
     built or imported under QEMU.

  Done when every lane builds both wheels from the image's interpreters and passes
  `Test/python` on each, Windows arm64 on the `windows-11-arm` device.

- [ ] **The NVIDIA packages have not run on a GPU they support** (S, ★★★). The Linux and Windows packages are built and
  passed on the CPU, and hosted runners have no GPU. Done on an RTX 30xx or newer when
  `compare_detector_parity.py` passes against the CPU and the profile shows the provider; the hub's
  `docs/gpu-artifact-receipts.md` has the commands. DirectML on an NVIDIA card is unproven too.
  The owner runs this on a machine with an NVIDIA GPU. No release until this and the Linux AMD check are done.

- [ ] **AMD's plugin MIGraphX provider has not run from a package on a card** (M, ★★★; hub CON231 step 2).
  `ExecutionProvider::MigraphX` registers `libmigraphx-ep.so` through the hub's `Src/ort_plugin_eps.hpp`; with that
  change (783eff5) the demo detector passed detector parity against the CPU on the RX 9070 XT. Since b133250 (hub
  2106f44c compares the AMD AppImage's ORT core after the image's strip) and e6cf3bd, `[ci gpu-lin]` builds the
  amd-x64 packages in `:latest-rocm` and their clean-host job passes (run 45987755762). Under WSL on the RX 9070 XT
  even a plain HIP copy does not return (hub CON202), so the card run takes native Linux: the owner runs it under
  Ubuntu on that machine.

  Done when on the card `profile-gpu-candidate.sh <dir> models/deim_dfine_n_coco.onnx migraphx` passes on those
  packages: `compare_detector_parity.py` against the CPU, and the plugin's operators in the profile under the provider
  name `MIGraphX` (the hub's `verify_ort_profile.py` expects that name, and `test-diagnose-migraphx-detector.sh` reads
  it from the pinned hub's table, so only a card shows a mismatch). Then run the commit suite once with
  `-DKATAGLYPHIS_TEST_MIGRAPHX=ON`.

  2026-12-08, local in `:latest-rocm`: `scripts/linux/check-migraphx-plugin-image.sh` ran the DEIM detector through the
  image's module on the RX 9070 XT. The MIGraphX session places every node on `MIGraphX` in one partition and none on
  the CPU (2026-11-07: 13 on the CPU). Still open: the package run, the parity against the CPU and the commit suite.

  Stand-ins the pinned hub may now replace: `accelerantgine_keep_module_in_appimage` (`cmake/OrtPackageVariant.cmake`),
  as the hub's `patchelf-keep-glibc.sh --keep-ort` keeps `libmigraphx-ep.so` too; `verify_plugin_texts`
  (`verify-gpu-packages.sh`) and the inventory's `tree` text, as the hub has `stage_plugin_ep_notices`
  (`ort-runtime-bundle.sh`) and `ort_package_verify_amdgpu` (`ort-package-proof.sh`) for the plugin's `licenses/` and
  `provenance.txt`.

- [b] **CUDA still loads through the in-tree provider** (M, ★★; blocked on the hub's new NVIDIA image, CON233). Owner
  decision 2026-11-12: only AMD moves now. The hub's contract (`docs/consumer-image-contract.md` § *The CUDA plugin
  EP*) says the new `:latest-nvidia` builds `libonnxruntime_providers_cuda.so` as a plugin without `GetProvider`, so
  `SessionOptionsAppendExecutionProvider_CUDA` stops working there: a C++ consumer registers that file once per
  process as `CUDAExecutionProvider`. Here that is one more row in `Src/ort_plugin.hpp`, naming a CUDA
  `PluginLibrary` that the hub's `ort_plugin_eps.hpp` would have to add beside `migraphx` (the module already sits
  beside `libonnxruntime.so.1` in the GPU prefix and in a package), and the
  CUDA branch and `run_one_cuda_kernel` in `Src/onnx_inference_engine.cpp` then go through `append_plugin`.
  `CPackOptions.cmake` and `verify-gpu-packages.sh` keep the wheel proof, since that module is the GPU wheel's.
  Done when the NVIDIA packages' card run (two entries up) passes on that image. Until it is published, a build may
  meet either form of the module.

- [ ] **`WebRTCStreamer` reads its bus on the caller's main context** (M, ★★). The first half is done
  (2026-11-17): GStreamer has one owner, `kataglyphis.gstreamer_runtime`, that both classes initialise, parse and
  deinitialise through, so the scanner failure is seen whichever initialises first, a deinit with a live pipeline
  is refused and an init after a deinit fails instead of crashing; and `Error` stays until `stop()` or
  `configure()`, so the CLI's latch is gone. Left, once the sporadic WebRTC segfault (its own entry) has a stack,
  because it is the same code: read the bus with a sync handler or give the loop its own `GMainContext` (the watch
  sits on the caller's context, the loop on the global one), and drop the second bus reader in `stop()`.

- [b] **The six tensor builders wait for the hub's nnstreamer decision** (S, ★). `Src/gstreamer_pipeline.cpp`'s
  tensor pipeline builders are called by tests only; hub CON185 and CON198 decide whether the image gets their
  elements, and the owner chose on 2026-11-15 to keep them until then. On the day the elements arrive
  `GStreamerPipeline.TheInferencePipelineNeedsNnstreamer` would skip, and so fail the Linux no-skip rule. The other
  unread fields (`class_confidences`, `output_path`, `PipelineConfig::timeout_ms`) are deleted.

- [ ] **C++ gates from the BeschleunigerBallett comparison** (M in all, ★★★; owner D1 to D12, 2026-11-21, as
  recommended). Each step is one commit, cheapest first; the shared pieces are hub CON290 to CON296. Steps 1 to 5 and
  7 to 11 are done (64a7638 to 3a16c0b, 2026-11-21 to 11-23). (6) **In source:** an upload runs after a failed build
  when its files exist (`failure() && hashFiles(...)`; on success an empty one still fails), the docs after the
  release, HTML only on pushes and the external link check weekly in `docs-linkcheck.yml` (D6), the wheel step named
  without a Python version. Left: a red run that still uploads its packages. (12) The GPU candidate lanes once after
  11 (owner hardware). (13) With the first real bridge: an unwinding `[profile.bridge]` with a configure-time check
  (D4), scoped cargo gates, the crate budget and forbid list, a parity suite as the deletion gate. (14) After CON145:
  no configure-time `cargo install cxxbridge-cmd`. Beyond the detector-math target the owner placed after the add
  demo (below), no new C++ fuzz targets or mutation recipes for `yolo_math.cpp`, which moves to OxidANT later.

- [ ] **The detector's math has no target of its own** (S, ★). Since 2026-11-16 `Src/yolo_math.cpp` holds it as a unit
  of `kataglyphis.yolo_detector`. A separate static target is wanted for coverage-guided fuzzing; its flags must match
  on every compiler and the riscv64 cross build. Unblocked: the owner placed it after OmniAccelerANT drops this
  submodule (2026-11-21), which it did in ce9f9db91 (2026-11-23), taking the Flutter plugin's build out of those
  conditions. The detector stays in C++ for months (the oxidation item below), and the fuzz target then serves as an
  oracle against the Rust port.

- [ ] **Oxidation: the text engine is the pilot** (L, ★★; owner D2 to D4, D6, D16, D17, 2026-11-21). The oxidation
  review found one subsystem OxidANT already does in full: `kataglyphis_text` matches `text_generation.cpp` call for
  call and checks more strictly, and no family program calls this text path. Until the pilot the C++ engine is
  frozen: new text features go into OxidANT only. Order: (1) is done, OmniAccelerANT dropped this submodule
  (ce9f9db91, 2026-11-23). (2) `third_party/OxidANT` and a new bridge crate in OxidANT's workspace (one area per
  file, every call one `guarded()`, errors as values, text as bytes, imported LOCKED with the bridge profile, as
  BeschleunigerBallett does) replace `Src/rusty_code` in the same commit, so libAccelerANTgine holds one Rust
  staticlib (D4); licenses come from OxidANT's policy with BB's forbid list and a package budget, the audit covers
  OxidANT's lock, and every lane runs, ASan and TSan included. (3) A pull API (`next_piece()`) with lock-step cancel
  behind a run-time switch read once from the environment, and a differential suite over `fixture.json` and
  text-generation-v1. (4) The flip on evidence, then about 735 lines of `text_generation.cpp` go; the `.ixx`, the C ABI
  and the nanobind wheel stay as adapters. The detector's decode and preprocessing stay here until OxidANT has a crate
  without ORT for them; ModelANT's raw-head cases replay here and NMS sorts stably (cedb886, D6).

## Recorded probes

- **llguidance accepts the hub tiny model's tokenizer** (S, ★★). Probe of 2026-11-01 in
  `ghcr.io/kataglyphis/kataglyphis_beschleuniger:latest` (index `7d4d4129`, GenAI 0.17.0 built
  `--use_guidance`): `OgaGeneratorParamsSetGuidance("json_schema", …)` on the model
  `tiny-genai-model.py` writes is accepted, so the schema tests run on that model and SmolLM2-135M
  is not needed as a fallback. A loose schema lets greedy decoding loop on whitespace inside `{`;
  the tight schema
  `{"type":"object","properties":{"a":{"type":"string","maxLength":3}},"required":["a"],"additionalProperties":false,"x-guidance":{"whitespace_flexible":false}}`
  decodes the prompt `abc` to `{"a":"#$%"}`, then the end token 256. SmolLM2-135M accepts the same
  schema (`{"a":"par"}`). At temperature 1.0 with `top_k` 0 the tiny model gives seed 1 a sequence
  that leaves the successor chain within 24 tokens and seeds 2 to 4 the chain itself, so four
  seeds give two distinct sequences. The Windows chain builds GenAI with llguidance too, so the
  schema tests expect an answer there (2fb3ab7).

## Quality queue

The top 5 of `logs/code-quality/queue.md` (`bash scripts/linux/quality-report.sh`), leaving out `doc-dupes-hub.allow`, which the owner keeps in every AGENTS.md; re-sync when it moves.

Owner decision 2026-11-20: only real code duplicates are merged; a pair that shares a parameter block or a test's setup
frame stays, and a deliberate one gets a `code-dupes.allow` row with its reason. The rows below are of that kind.

- [ ] `code-dupes.allow:2` budget 19 (allow_budget_total): `Build-Windows.ps1`'s release and MSIX steps share the build-step frame
- [ ] `scripts/windows/tests/MediaRuntimeReuse.Tests.ps1:54` 21 shared shingles with scripts/windows/tests/MediaRuntimeReuse.Tests.ps1:80 (duplicated_blocks): both tests build a fake image under `GSTREAMER_BIN` and expect its refusal
- [ ] `scripts/windows/tests/MsixLicenseWiring.Tests.ps1:18` 16 shared shingles with scripts/windows/tests/ThirdPartyNoticesWiring.Tests.ps1:30 (duplicated_blocks)
- [ ] `Test/commit/cli_stream_status_test.sh:28` 14 shared shingles with scripts/linux/check-package-fresh-registry.sh:49 (duplicated_blocks)
- [ ] `scripts/linux/tests/test-ort-package-variant.sh:47` 14 shared shingles with scripts/linux/tests/test-ort-package-variant.sh:80 (duplicated_blocks)
