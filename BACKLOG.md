# Backlog

Entries use the agentic loop's checkbox markers, `- [ ]`, `- [b]` and `- [x]`
([`windows-agentic-loop.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/windows-agentic-loop.md#prerequisites)
says what each means). Effort S/M/L, impact ★ … ★★★.

## Open

- [ ] **The detector still boxes one animal twice** (S, ★★). DEIM-D-FINE-N often gives two rows for one animal. OxidANT drops a
  box since 2026-12-29 when it overlaps a better one of its class by more than half
  ([how it was chosen](https://github.com/Kataglyphis/OxidANT/blob/develop/docs/running.md#one-box-per-object)): 12 instead of 16
  false boxes on 50 labelled photos, no cat lost. Here every row is drawn. Do it after the decode, since ModelANT's contract
  keeps all rows. Done when the engine draws two boxes on ModelANT's `two_cats.png` at score 0.25.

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

- [ ] **Four GPU cases are unproven** (S, ★★). The four GPU packages of 0.0.6 passed on an RTX 2080 and an RX 9070 XT.
  Open: `--device-id 1` on a host with two cards, a card without a kernel, the text generator with `Cuda`, and DirectML
  on an NVIDIA card.

- [ ] **The commit suite has not run with MIGraphX on a card** (S, ★★; hub CON231 step 2). Run it once in `:latest-rocm`
  with `-DKATAGLYPHIS_TEST_MIGRAPHX=ON`. The packages passed on the RX 9070 XT on 2026-12-26.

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
  11 (owner hardware). (13) is done with the first real bridge
  (2026-12-27) but for scoped cargo gates here; OxidANT's own lanes lint and test the crate. (14), no
  configure-time `cargo install cxxbridge-cmd`, is done (2026-12-25); without the tool in the image (hub CON145), each
  fresh build folder compiles it. Beyond the detector-math target the owner placed
  after the add demo (below), no new C++ fuzz targets or mutation recipes for `yolo_math.cpp`, which moves to OxidANT
  later.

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
  (ce9f9db91, 2026-11-23). (2) and (3) are done (2026-12-27): `kataglyphis_accel_bridge` from
  `third_party/OxidANT` replaced `Src/rusty_code`, `KATAGLYPHIS_TEXT_ENGINE=oxidant` picks its engine, and
  `Test/commit/text_engine_test.cpp` compares both. (4) The flip on evidence. Before it, OxidANT must take a `tool`
  message through the bridge, and the `<think>` rows of `text_generation.rst`'s table need a decision. Then about 735 lines of `text_generation.cpp` go; the `.ixx`, the C ABI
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

- [ ] `scripts/windows/tests/MediaRuntimeReuse.Tests.ps1:54` 21 shared shingles with scripts/windows/tests/MediaRuntimeReuse.Tests.ps1:80 (duplicated_blocks): both tests build a fake image under `GSTREAMER_BIN` and expect its refusal
- [ ] `scripts/windows/tests/MsixLicenseWiring.Tests.ps1:18` 16 shared shingles with scripts/windows/tests/ThirdPartyNoticesWiring.Tests.ps1:30 (duplicated_blocks)
- [ ] `Test/commit/cli_stream_status_test.sh:28` 14 shared shingles with scripts/linux/check-package-fresh-registry.sh:49 (duplicated_blocks)
- [ ] `scripts/linux/tests/test-ort-package-variant.sh:47` 14 shared shingles with scripts/linux/tests/test-ort-package-variant.sh:80 (duplicated_blocks)
