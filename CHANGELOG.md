# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

`CMakeLists.txt` declares the `VERSION` CPack stamps into every artifact, and
every push to `main` releases `v<that version>` once every lane is green
(`release.yml`, first run 2026-10-16 for 0.0.1), with this file's
`## [<version>]` section as the notes. So before a merge, raise the version and
turn `## [Unreleased]` into that section.

Anything that moves the C ABI belongs in the **Changed** list below, with what
an embedder has to change.

## [Unreleased]

## [0.0.7] - 2026-12-30

### 2026-12-30 — The NVIDIA packages ran on no card

- **No NVIDIA package of 0.0.7 has run on an NVIDIA card.** They are built and start on the CPU of a clean machine. The
  owner ships this one version without that check; the next one needs it again. 0.0.6 is the last version tested on one.
- The AMD packages run on an RX 9070 XT before this version goes to `main`: DirectML on Windows, MIGraphX on Linux.

### 2026-12-29 — One ONNX Runtime session, in Rust

- `OnnxInferenceEngine` runs OxidANT's session. The C++ session, the plugin registration and the checks of a CUDA and an
  AMD card are gone from `Src/`. The C ABI does not change.
- **Added:** `ExecutionProvider::Qnn` (a Snapdragon's NPU) and `ExecutionProvider::SpacemiT` (a K3's AI cores), in C++,
  Python and the demo's `--device`. Neither has run through this library on its hardware yet.
- **Fixed:** two threads that ran one engine on MIGraphX crashed the process, if the model has dynamic sides. An engine
  on MIGraphX now takes one run at a time, as on DirectML.
- **Changed:** `run_inference` borrows the caller's buffer. `run_inference_in_place` is gone; call `run_inference`.
- **Changed:** MIGraphX keeps the compiled model in the user's cache folder, so only the first load is slow.
- **Changed:** DNNL computes with `intra_op_num_threads` threads. It took one per physical core before.
- **Changed:** a DirectML that cannot start is `ProviderUnavailable`, no longer `SessionCreationFailed`. The texts of
  `provider_error()` are OxidANT's.

### 2026-12-29 — The detector runs in the browser

- Two demo pages find objects in a picture or the camera on the visitor's own machine: the
  [stable one](https://hardwareacceleratedai.jonasheinle.de/stable/app/) from each release and the
  [develop one](https://hardwareacceleratedai.jonasheinle.de/develop/app/) ([how](docs/source/webassembly.rst)).
- They speak English, German and French, the names of the objects too, and carry the family's font, logo and sky compass.
- A small chat answers there too, in English and on the visitor's own CPU: SmolLM2-135M on the Rust text engine. It loads
  about 140 MB, and only after a click.

### 2026-12-29 — One box per object

- The detector drops a box that overlaps a better one of its class by more than half. DEIM-D-FINE-N often boxed one animal
  twice. Programs that count or draw boxes get fewer; no interface changes
  ([the rule](docs/source/inference_preprocessing.rst)).
- `decode_objects` in the C++ module does it. `decode_detections` still gives every row.

### 2026-12-29 — A release is built once

- `release.yml` with `candidate=true` builds a release on `develop` and keeps its files. `main` then publishes them for
  exactly that commit and builds nothing again ([how](docs/source/ci.md)). The candidate publishes the docs site too.

### 2026-12-29 — Text generation and the detector's maths are Rust only

- Text generation always runs on OxidANT's engine, in Rust. The C++ engine beside it is gone. The C++, C and Python
  interfaces do not change, but some answers and refusals do
  ([what differs](docs/source/text_generation.rst)).
- A frame's preparation, the reading of a model's boxes and the class names come from OxidANT too, the code its own
  apps run. The results are ModelANT's contract values, as before.
- The library's Rust part is now one crate of OxidANT, a new submodule: run `git submodule update --init --recursive`.
  It replaces the example crate `Src/rusty_code`.
- The packages list the licenses of that crate's dependencies.

### 2026-12-27 — gersemi formats the CMake files

- cmake-format is gone here: it has no maintainer, and the hub moved to gersemi. The CMake files are laid out anew and do the same.

### 2026-12-27 — The same badges as every repository

- The badges follow the hub's one set: the same names in the same order in every repository, and the rest behind
  `All workflows`. A badge turns red only for a run on the default branch.

### 2026-12-27 — A release page says which file you need

- The page of a release opens with a table of the downloads, as OmniAccelerANT's does.
- The file names lose the build type and the compiler: `AccelerANTgine-0.0.7-Linux-x86_64.deb`, not
  `AccelerANTgine-0.0.6-Linux-x86_64-Release-Clang-23.1.7.deb`. Windows files say `Windows`.

### 2026-12-27 — The hardware in the README

- The README has a table of the hardware that the engine runs on, and of what is released for it.

### 2026-12-26 — No second build after a merge

- A push to `develop` skips its Linux x64 build when the merged pull request was green with exactly the same files. The
  nightly run and a release always build.

## [0.0.6] - 2026-12-26

### 2026-12-26 — An AMD card can be checked under WSL

- `gpu_hand_run.py` checks the AMD packages for Linux under WSL too. It refused that before, because an AMD card hung
  there. `--copy-cuda` fetches the libraries for a first NVIDIA run under WSL
  ([how](docs/source/execution_providers.rst)).
- `profile-gpu-candidate.sh` ends a demo that hangs after 45 minutes, or after `PROFILE_GPU_TIMEOUT` seconds.

### 2026-12-25 — CUDA is a plugin in the NVIDIA images

- ANTfrastructure's NVIDIA images build ONNX Runtime's CUDA provider as a plugin since 2026-11-28, and the call the
  engine used fails with it. The engine now registers `libonnxruntime_providers_cuda.so`, or
  `onnxruntime_providers_cuda.dll` on Windows, as it does AMD's module, by the names and rules of the hub's
  `ort_plugin_eps.hpp`.
- `provider_available(Cuda)` says whether that file lies beside the loaded ONNX Runtime. A missing module, a failed
  registration and a card that is not there are `ProviderUnavailable` with the reason in `provider_error()`. A failed
  registration was `SessionCreationFailed` without a reason.
- A card without a CUDA kernel is named again. The plugin's error no longer holds the name
  `cudaErrorNoKernelImageForDevice` that the probe looked for, so the texts now come from the hub's `lacks_cuda_kernel`.
- `device_id` still is the card's number in CUDA, although the plugin lists the cards in the system's order.
- The text generator registers the plugin before GenAI loads a model with `Cuda`. Unregistered, GenAI asks the module for
  the entry it no longer has. Without the module `initialize` is `ProviderUnavailable` and `last_error()` names the file.
- `check-clean-host-inference.sh` asks an NVIDIA package for `cuda` as it asks an AMD package for `migraphx`: without the
  vendor's runtime the request must fail on the packaged module.
- No NVIDIA card has run this yet (`BACKLOG.md`).

### 2026-12-25 — A GPU package ships only after a run on a GPU

- A release took every GPU package that started on a runner without a GPU. It now ships one only with two receipts for
  its exact bytes: the clean runner's, and one from the owner's machine, where ANTfrastructure's `gpu_hand_run.py` runs
  the check. `release.yml` waits for the owner's approval and fails without them. The Linux arm64 packages for NVIDIA
  no longer ship, because nobody has a machine to check them on, and a release no longer builds them.
- `.github/gpu-packages.json` names the packages and their checks once, and `gpu-receipt.yml` files a receipt. The jobs
  for self-hosted runners are gone, with the inputs `verify-gpu`, `promote-verified` and `amd-device-index` and our
  scripts for the matrix, the producer's proof and the promotion. ANTfrastructure's workflows and scripts replace them.
- `Test-GpuPackage.ps1` checks the finished Windows ZIP for both receipts. Those steps stood in the workflow, and
  ANTfrastructure's `WindowsGpuPackageCheck.Common` has the ones that every repository needs. The clean runner now
  starts the program from the ZIP, not from the build's folder.
- `ci-gpu-candidate.sh` reads `GPU_VENDOR` instead of `GPU_VARIANT`, and checks the image with ANTfrastructure's
  `check-gpu-image-runtime.sh`. That one also wants the ONNX Runtime headers, and for AMD the plugin's texts.
- The build job now runs the clean host's commands with stand-ins before it pulls the image, and fails when one checks
  nothing. ANTfrastructure's `gpu_packages.py` asks in the first job whether the pinned hub has what we call. CMake
  asks it too, and the list is in `.github/gpu-packages.json`. `cmake/VerifyGpuPackagingHub.cmake` is gone.
- A Windows GPU build uploads the folder `source-offer` beside its candidate, and the release collects it. A candidate
  holds packages only, so FFmpeg's sources would otherwise stay behind. The build fails when the folder is missing.

### 2026-12-25 — The hub puts GStreamer into the packages

- Linux: `CPackOptions.cmake` still names the plugins, and the hub's `gstreamer-bundle.sh` copies them, the plugin scanner
  and the NSS modules. The packages hold the same GStreamer files. New: packing stops when an NSS module is missing.
  Before, such a package was made, and its WebRTC streams carried no media.
- The hub's launcher now unsets the host's GStreamer variables itself, so `isolate-package-gstreamer.sh`, which rewrote the
  finished launcher, is gone.
- The GPU packages take glibc's library names from the hub's list. It adds `libmvec` and the `libnss_*` modules, which must
  come from the same glibc as the rest.
- Windows: the build finds the image's plugins and scanner through the hub, and names an optional plugin that is missing.

### 2026-12-25 — The packages say where the source of their libraries is

- `THIRD-PARTY-NOTICES.txt` names, for each library under a GNU or Mozilla licence, the source of exactly the shipped
  version and the patches of the image build. It gave the project's repository or homepage before. Libraries of Ubuntu
  are listed with their source package. The install stops when an address is missing.
- The Windows GPU packages carry the image's source offer for FFmpeg, x264 and x265 in `licenses/ffmpeg-source/`, and
  the release carries the source archives. This needs an image that holds the offer; with an older one the workflow stops.

### 2026-12-25 — The licences of the native libraries come from the hub

- `packaging/third-party/components.json` keeps only the file names of 23 libraries. Name, licence, addresses and texts
  come from ANTfrastructure's licence catalogue, which took them from the upstream files of the shipped versions. The
  16 texts under `packaging/third-party/texts/` are gone.
- The notices change where those files say something else. GStreamer also has parts under LGPL-2.1, BSD and MIT, and the
  list now says which. `intl-8.dll` is proxy-libintl under LGPL-2.0-or-later, not GNU gettext. AMD's plugin module names
  the licences of the code linked into it.
- DirectML's licence and third-party notices now travel along. The packages only linked to them before.
- ONNX Runtime and OpenVINO also get the texts of pthreadpool, FXdiv, FP16, TernOCL and others, which their own notices
  leave out.

### 2026-12-25 — The placeholder licence text and the sponsor file's copy are gone

- `LICENSE.rtf` held one sentence and no licence, and nothing read it. The MSI makes its RTF from `LICENSE`.
- `.github/FUNDING.yml` is gone. GitHub shows the one in the account's public `.github` repository.

### 2026-12-25 — The benchmark's load comes from the hub

- `quality-report.sh --perf-host` takes the prompt, the reply's length, the follow-up questions and the run counts from
  ANTfrastructure's `perf-host.json`, as the other repositories do. The values are the same, so the baselines stay.

### 2026-12-25 — One proof for the chain's ONNX Runtime

- The configure asks ANTfrastructure's `ChainOnnxRuntime.cmake` whether ONNX Runtime and GenAI are the family's own
  build, and where AMD's plugin module is. `accelerantgine_assert_ort_chain_build` and
  `accelerantgine_amdgpu_ep_module` are gone, and so are the suites and recipes that moved with them.
- The proof is now a whole source path in the library, not only the folder. The image's libraries hold one.

### 2026-12-25 — More comes from ANTfrastructure

- The eight shared C++ headers are read from the submodule through the hub's target `kataglyphis_native_headers`. Their
  copies in `Src/` and `Test/common/` are gone.
- `bundled_gstreamer.cpp` finds the library's folder with the hub's `module_directory`, in one loop for Linux and
  Windows. `--gst_check` compares the plugin folders through the hub's `path_from_utf8`.
- GCC builds no longer pass `-MMD`. It kept the submodule's headers out of the dependency files, so a changed header
  would not have rebuilt the library. CMake writes these files itself.
- The flags of the lint gates stand once, in the `[lint-gates]` table of `quality-report.toml`.
- The Pester suites run on Linux in the hub's `cmake-product-pester.yml`, without the image.

### 2026-12-25 — The GPU packaging follows the hub

- Three steps of `linux-gpu-candidate.yml` called ANTfrastructure's GPU actions at a commit of 31 October and missed
  every later fix. They now call them at `develop`, as all other steps do.

### 2026-12-25 — The Windows GPU packages compare detections

- `scripts/windows/check_gpu_detector_parity.py` runs the demo of an unpacked Windows ZIP on one photo, on the CPU and
  twice on the GPU, with ANTfrastructure's `check_detector_parity.py`. The Windows GPU job read only which provider ran,
  so wrong detections would have passed. It now ends with this check, which also works by hand.
- The AMD package of 3 November (0.0.3) passes it on an RX 9070 XT with DirectML.

### 2026-12-25 — A TOML config path that is a device or a folder is refused

- `load_inference_config`, which reads the demo's `--config`, opened whatever existed. A folder was a `ParseError`, and
  a terminal or another endless device could block it. Folders, devices, pipes and files that cannot be opened are now
  `FileNotFound`, as `load_webrtc_config` has it.
- Both loaders take the file check and `first_error` from the internal module `kataglyphis.config_file`.

### 2026-12-25 — The packages name spdlog and fmt

- Every package and the wheel link spdlog and the fmt it bundles, but the notices named neither. Both licence texts now
  travel along.
- The configure stops when linked code has no row in `packaging/third-party/components.json`, and names its licence
  file. Until now only shipped files were checked, so such a gap went unnoticed.

### 2026-12-25 — The configure no longer installs cxxbridge

- Without a `cxxbridge` on the host, the configure ran `cargo install cxxbridge-cmd` into the user's cargo folder, and
  Corrosion used it. Now Corrosion builds the version `Src/rusty_code/Cargo.lock` names in each fresh build folder, as it
  already did next to another version. The CMake variable `CXXBRIDGE_CMD_VERSION` is gone.

### 2026-12-25 — GSL is gone, because nothing used it

- Every configure fetched Microsoft's GSL, and the library and three test suites linked it. No source includes a header
  of it, so the fetch and the links are gone.

### 2026-12-23 — The riscv64 build finds the C++ standard module

- With the new CI image, CMake stopped at its first compiler check: `Cannot find source file: .../bits/std.cc`. The
  map of the standard library's modules pointed nowhere. The ANTfrastructure pin moves to the commit that repairs it.

### 2026-12-23 — The x64 packages carry OpenVINO

- The amd64 CI image of 23 December links FFmpeg's `libavfilter` against OpenVINO, so packing stopped at the missing
  `libopenvino_c.so`. The packages now bundle it, and the notices list OpenVINO with its licence texts.

### 2026-12-23 — The weekly link check has a start page

- `docs-linkcheck.yml` writes `docs/source/index.md` from the README first, as `ci-docs.sh` does. The page is no longer
  tracked, so the check of 21 December ended at "unable to load the master document".
- `ci-run-all.sh` loses `--release-appimage-out-dir`. It passed a flag `ci-release.sh` refuses, and no lane used it.

### 2026-12-23 — The PGO training finds its DLLs

- The first nightly training stopped with `0xC0000135`: `perfTestSuite.exe` lies beside `bin\`, which holds the engine,
  ONNX Runtime and GStreamer. The hub's driver now puts that folder first on the path of each training run.

### 2026-12-23 — Two tests use the hub's stand-ins

- `test-static-analysis-gates.sh` runs `run-static-analysis-format.sh` over the hub's stand-in tools instead of its own.
  It now also checks which folders clang-format, clang-tidy and IWYU read.
- `WindowsGpuImagePreflight.Tests.ps1` takes its GPU image from the hub's fixture and tests only what
  `Test-WindowsGpuImage.ps1` decides itself. The hub tests the comparison with the wheel.

### 2026-12-23 — The Doxygen settings come from the hub

- `Doxyfile.in` names only this project's own settings, 9 lines instead of 2,883. The rest comes from the hub's
  `Doxyfile.base`, which BeschleunigerBallett uses too. The API pages and all 1,777 graphs stay the same.
- The documentation's version is the project's own. It said 1.3.
- A debug build no longer runs Doxygen. `ci-docs.sh` does, or `cmake --build build --target doc_doxygen`.

### 2026-12-23 — The hub checks the finished Linux GPU packages

- `verify-gpu-packages.sh` names the places of our files, and the hub's command of that name opens and checks the
  packages. CPack's AppImage hook calls the same command, so an AMD AppImage without the plugin's texts now stops there.
- A DEB for another architecture is refused.

### 2026-12-23 — One check for the finished Windows GPU packages

- `Test-WindowsGpuPackages.ps1` lists each file of a package once. The hub's `Assert-PackagePayload` compares the ZIP,
  the MSI and the MSIX with that list and refuses any other ONNX Runtime DLL.

### 2026-12-23 — The finished Linux packages are checked by the hub

- The hub's hardening gate now looks into the packages itself, so our own script for it is gone. It also reads the
  AppImage, which nothing checked before.
- The release build installs the finished Flatpak and starts the program, its GStreamer check and the demo. Until now
  nothing ever started it.

### 2026-12-23 — The script suites run through the hub

- The lint workflow and the push hook run the script suites through the hub's shared runner, side by side, each with its
  own temp folder and a time limit. A job and a loop of our own are gone.

### 2026-12-23 — Environment variables and test files come from the hub

- The log level and the suites' settings are read through the hub's `shared/native/environment.hpp` (asset
  `environment-native`), an exact copy like the other shared headers.
- Every test file and folder comes from the hub's `shared/native/temp_files.hpp` (asset `temp-files-native`), under a
  name of its own. Three tests used a fixed folder, so two runs on one host shared it.
- The test that every lane script refuses a host run starts each script now, through the hub's
  `t_assert_container_only`. Before, it searched most of them for the call.

### 2026-12-22 — The MSIX carries every license text

- The MSIX lacked the notice of the Visual C++ runtime it ships. It now takes the bundle's whole `licenses` folder.
- The Windows build compares every license text of the bundle with the ZIP, the MSI, the MSIX and, for the first time,
  the NSIS setup. Before, it looked for the notice list and the two ONNX Runtime texts only, and never opened the setup.
  ANTfrastructure's build driver does this now, so the check left this repository.

### 2026-12-22 — The release check compares every license text

- `ci-release.sh` compares each text below the install tree's `share/licenses` with every DEB, tarball, Flatpak and
  AppImage, 178 texts at the moment. Before, it compared four. An AppImage unpacks itself once for all of them, through
  ANTfrastructure's `verify-package-licenses.sh`.

### 2026-12-22 — The demo starts from the MSIX

- Windows refused to start `AccelerANTgine_demo.exe` from the installed MSIX, because the manifest did not name it.
  Now it does, and both programs have an alias: `AccelerANTgine` and `AccelerANTgine_demo` run from any shell.

### 2026-12-22 — CI installs every Windows installer

- `windows-x64.yml` and `windows-arm64-cross.yml` install the MSI, the MSIX and the NSIS setup on a runner without the
  build image, through ANTfrastructure's shared check. The demo must load the packaged ONNX Runtime there. Only the
  arm64 setup was installed before.

### 2026-12-22 — The GPU package checks run on the hub's functions

- `verify-gpu-packages.sh`, `profile-gpu-candidate.sh`, the detector parity check and `gpu-promotion-metadata.py` use
  ANTfrastructure's checks for finished packages. An AMD package's ONNX Runtime is now proved against the image's wheel
  in all three formats; the tarball and the DEB were compared with the image's CPU build before.
- A packaged program sees no inherited `KATAGLYPHIS_*`, `ORT_*`, `MIGRAPHX_*` or `GST_*` setting at all. Before, lists
  named the ones to clear.
- `Test-WindowsGpuImage.ps1` and `Test-WindowsGpuPackages.ps1` use the hub's `Assert-ChainOrtGpuRuntime`. It covers the
  DNNL provider that the images now have, and holds a bundle's ONNX Runtime licence texts to the wheel's.
  `WindowsGpuCandidate.Common.psm1` is gone, and so is the preflight's `-ScratchRoot`.
- `lint-gates.yml` runs the push hook's `pre-push-checks.sh` on each pull request: every suite in
  `scripts/linux/tests/` but the one that needs a built demo. It had listed 18 of the 36 by name, and the suites of
  the GPU scripts ran only in lanes that start by hand.
- The staged Windows suites get ONNX Runtime GenAI through the hub's `Copy-ChainGenAiBeside`. This repository's own
  function had the same name to PowerShell and is gone.
- Fixed: with `promote-verified`, the clean-host job of `linux-gpu-candidate.yml` always failed. It then downloaded an
  artifact that only a run without promotion uploads.

### 2026-12-22 — Build policy and analysis gates come from the hub

- `cmake/ProjectOptions.cmake` calls the hub's `myproject_set_exceptions` and `myproject_require_cpp_modules`, and the
  hub names the clang-cl Debug runtime. What compiles stays the same in every Linux preset. The options
  `myproject_ENABLE_GLOBAL_HARDENING` and `WINDOWS_CI`, which nothing set, are gone.
- `kataglyphis_add_test_suites` picks the test suites of each build type, and the log level reaches spdlog through the
  hub's `log_level.hpp`.
- `run-static-analysis-format.sh` runs the hub's whole gates; `scan-build-cxx.sh` and its recipes moved there with them.
  `--direct-analyze` is gone: it ran `clang++ --analyze` without the build's flags.
  With `--build-dir`, the script now also writes a missing compile database there; it went to the preset's own folder,
  and clang-tidy and IWYU then found none.
- The AMD plugin's stand-ins are gone. The hub's AppImage step already leaves `libmigraphx-ep.so` alone, and its
  `verify_plugin_ep_notices` compares the packaged licence texts with the image's.
- `Start-Windows.ps1` leaves it to the hub to name the DLL a program could not find.

### 2026-12-22 — PGO, coverage and the shared scripts come from the hub

- Release builds read a PGO profile again, and this time something writes it. `windows-pgo.yml` runs
  `Build-Windows.ps1 -PgoTrain`, which builds clangcl-release instrumented (the new `Pgo` section), runs the perf suite
  and uploads the merged `pgo\AccelerANTgine.profdata` as `AccelerANTgine-pgo-profile`. It runs in the nightly round,
  on `[ci windows-pgo]` or `[ci pgo]`, and by hand. `windows-x64.yml` hands `develop`'s newest unexpired profile to its
  build, never one from another branch or a fork. Without one, Release warns and builds without PGO.
  `cmake/ProjectOptions.cmake` applies the hub's `myproject_apply_pgo`, which is OFF unless the driver sets it.
- `windows-x64.yml` passes `-Coverage`: Debug is instrumented and its tests' line cover lands in `logs\coverage`
  (the new `Coverage` section). The coverage step the port dropped on 2026-12-21 found no profile; this one does.
- `-ContinueOnError` is back. It is the hub driver's: one local run lists every failed step and still exits 1.
- `scripts/linux/run-in-container.sh` is the hub's `run-in-container-sh` template, declared in the manifest. Only its
  `RUN_IN_CONTAINER_ARGS` line is this repository's.
- `perf-host.sh` reads its text metrics' medians through the hub's `perf_text_median`.
- The third-party notices come from the hub's tree reader (`third_party_notices_core.py`).
  `scripts/packaging/third_party_notices.py` and its four lane recipes are gone.
- `submodule-pins.yml` stops pinning Pester 6.2.0; the hub reads `PESTER_VERSION` from its `versions.env`. The
  Windows Pester job is the hub's `cmake-product-pester.yml`, so its suites run at the hub's pin too, instead of a
  copied 6.2.0. So does the Linux lane's Pester step.

### 2026-12-21 — The GPU package fixture's MSI comes from the hub

- `WindowsGpuPackageFixture.ps1` builds its MSI through ANTfrastructure's `WindowsMsiDatabase.Fixture.psm1`, which
  OrchestrANT's DirectML test uses too. The hub pin moves to `2a12891f`, the first commit that has it.

### 2026-12-21 — The CI-image guard comes from the hub

- The CI-image guard `require_container_run` is ANTfrastructure's `linux/scripts/lib/container-guard.sh`;
  this repository's copy is gone. The hub pin moves to `8077d38`, the first commit that has it.

### 2026-12-21 — The Windows build is the hub's driver

- `Build-Windows.ps1` hands its parameters to ANTfrastructure's `Invoke-CmakeProductBuild.ps1`, which reads
  `Build-Windows.config.psd1`. The GStreamer, ONNX Runtime, GenAI and MSIX steps only this repo needs are hooks in
  `scripts/windows/modules/Accelerant.BuildHooks.psm1`; `-OrtVariant` becomes the driver's variant. The hub moves to `ae4146f`.
- The coverage step, which found no profile since the Debug preset leaves coverage off, and the PGO step, whose profile
  nothing read, are gone, with `-SkipPGO`. So are `-SkipStaticAnalysis`, `-SkipScanBuild`, `-ContinueOnError` and
  `-StopOnError`, which no step read.
- The arm64 ASan suite's `tests.json` entry names `debug_crt`, so the hub's runner finds the debug CRT itself.
- The MSIX input checks and the critical MSIX step are the driver's now; the Pester suites read the hooks, the settings
  and the driver's plan instead of the script's text.

### 2026-12-21 — The skip gate is the hub's report verifier

- `ci-run-all.sh --part skips` and `ci-build-and-test.sh` call the hub's `verify-test-reports.py --no-skips`, which
  grades every JUnit report of the leg and fails on any skipped, disabled or not-run case. `check-junit-skips.py`
  and its five recipes are gone; `test-junit-skip-gate.sh` feeds its fixtures to the hub's script and checks the
  wiring, with three new recipes. The verifier also fails a report with a failed case or none that passed.
- The hub moves to `f3f2f04`, which also lets `kataglyphis_crash_dump` be called from a sibling directory.

### 2026-12-21 — The fetched dependencies are pinned in the hub

- Abseil, googletest, GSL and Corrosion come from the hub's `cmake/FamilyDependencies.cmake`. googletest is now its release
  archive, whose digest GitHub publishes. The hub moves to `3c88216`.

### 2026-12-21 — The CMake presets come from the hub

- `CMakePresets.json` inherits ANTfrastructure's hidden base presets; every other resolved value stays the same. Renamed
  with the hub's spelling: `linux-debug-clang-tsan` is `linux-debug-tsan-clang` in `build-tsan-clang/`, and the test presets are
  `test-<configure preset>`. `linux-release-clang` builds in `build/` unless `--build-dir` says otherwise.
- The Windows lane runs the hub's `CMakePresets.Integrity.Tests.ps1`.

### 2026-12-21 — The static lane is green again

- `Test/fuzz/CMakeLists.txt` matches cmake-format again; the nightly static part had failed on it since 2026-12-18.

### 2026-12-21 — The compiler flags come from the hub

- `cmake/ProjectOptions.cmake` calls ANTfrastructure's `myproject_apply_compiler_build_flags`, as BeschleunigerBallett does,
  instead of its own copy. clang-cl builds now carry the hub's `-fms-compatibility-version` pin and drop `/RTC1` from Debug.
- Coverage flags come once, from the hub's `Tests.cmake` through `myproject_options`. The second, tree-wide block in
  `CMakeLists.txt` goes, so abseil, FuzzTest, googletest and the other dependencies are no longer instrumented.

### 2026-12-21 — The Windows lane keeps its compiler cache

- `windows-x64.yml` passes `compiler-cache-key: x64-windows` and `Build-Windows.ps1` restores and saves the sccache directory,
  so a nightly run on `develop` leaves its objects for the next run. Before, every Windows run compiled everything again.

### 2026-12-17 — The hook path and the ONNX Runtime test

- `AGENTS.md` sets `core.hooksPath` by absolute path, `"$(git rev-parse --show-toplevel)/…"`: the hub's lint gates warn that a relative one runs no hook in a linked worktree.
- `test-ort-chain-proof.sh` folds CMake's wrapped error text before it matches a phrase, so the temp dir's length
  no longer decides whether `is missing, so` straddles a line break and fails the run.

### 2026-12-17 — FuzzTest comes from the hub

- FuzzTest, its options and the fuzz suite come from ANTfrastructure's `cmake/KataglyphisFuzzTest.cmake`,
  which BeschleunigerBallett uses too. It fails the configure when the abseil pin is below FuzzTest's
  `absl_TAG`. `cmake/fuzztest_compat/` goes: FuzzTest builds against abseil `20260817.0` without it. The
  fuzzing tree's `-O1` comes from the hub, so `cmake/ProjectOptions.cmake` keeps `-O0` alone.
- `fuzz.yml` calls the hub's reusable fuzz lane, and `scripts/linux/ci-fuzz.sh` gives way to the hub's
  `linux/scripts/fuzztest-run.sh`; the kept corpus, its cache key, the schedule and the release gate stay.
- Under clang-cl ASan, abseil and FuzzTest now build with the tree's ASan, like the fuzz suite, instead of
  the suite dropping ASan to match them.
- FuzzTest moves from `704efb3` (`release_2026-06-29`) to `9a8a033` on `main`, which `.gitmodules` now
  tracks. The release reads an empty `std::vector<uint8_t>` corpus entry past its buffer, which
  `PreprocessFuzz.NeverReadsOutsideTheBuffer` could store; upstream fixed it in `39e5d58`.

## [0.0.5] - 2026-12-16

### Changed

- **CI runs in the family's three tiers.** A PR or a push to `develop` runs the cheap gates, GCC's x64
  `build-test` part and the Pester suites. The new `nightly.yml` (02:07 UTC, only when `develop` moved) runs
  both compilers with every part, the docs site and its publish, `mutations.yml`, `code-quality-report.yml` and
  `windows-x64.yml`, ending in `Nightly verdict`. `codeql.yml` calls the hub's reusable CodeQL workflow weekly
  and on every push to `main`. Every gate with a push or PR trigger has the family's concurrency group, which
  never cancels a `develop` run.
- `on-request.yml` has a group per run that never cancels, so each lane's own group still decides which request wins.
- The README shows the newest release in its Release row, by the
  [family's versioning rule](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/versioning.md).
- **The docs site has the family's one structure.** The hub writes the start page and the sidebar from the README's
  documentation table, so `docs/source/index.rst` is gone. The include graph page comes from the hub as well; the local `graphviz_generator.py` is gone.

### Changed (2026-12-14, local runs in the CI image with both sccache levels)

- `scripts/linux/run-in-container.sh` runs a command in the CI image through the hub's `run-in-ci-image.sh`, with the
  `aa-cargo` and `aa-sccache` volumes. The runner adds the S3 level from the host's key file and `RUSTC_WRAPPER`.
- Every `ci-*.sh` entry point and `run-static-analysis-format.sh` refuse a host run unless `KATAGLYPHIS_IN_CONTAINER=1`
  (`require_container_run` in `ci-common.sh`, `test-require-container-run.sh`); in CI the hub's container action sets
  the marker.
- The wheel builds configure with `COMPILER_CACHE=sccache`, as every preset does.
- ANTfrastructure moves to the runner whose S3 level and sccache volume are on by default, whose container action
  sets the marker, and whose git hooks run the lint gates through `scripts/linux/run-in-container.sh`.

### Added (2026-12-08, AMD's plugin MIGraphX EP checked on the card in the rocm image)

- `scripts/linux/check-migraphx-plugin-image.sh` runs the demo's `--device migraphx` in `:latest-rocm` with the image's
  module (`ORT_AMDGPU_EP_ROOT`, `libmigraphx-ep.so`), checks the profile with the hub's `verify_ort_profile.py` and
  prints the session placement from `migraphx_placement.py`, which registers the plugin through the hub's
  `ort_plugin_eps.py`. `ort-provider.sh` is the hub's `ort_select_provider`, adapted to `cpu` and `migraphx`; a missing
  module fails and never falls back to the CPU. The engine and the packaging need no change: they load the plugin since
  2026-11-12.
- On the RX 9070 XT (gfx1201), `--device /dev/kfd --device /dev/dri`, no `HIP_VISIBLE_DEVICES`: the DEIM detector's
  MIGraphX session places all nodes on `MIGraphX` in one partition and none on `CPUExecutionProvider`; the CPU-only
  session of the same model has 790 nodes. 2026-11-07 had 13 on the CPU. Packages, detector parity and the commit suite
  are not measured yet.

### Changed (2026-12-07, the MSVC runtime is pinned by the hub's `cmake/MsvcRuntime.cmake`)

- Every compiled target takes the runtime that `CMAKE_MSVC_RUNTIME_LIBRARY` names, and a configure that would still link
  another one fails. The pin and the check are the hub's `kataglyphis_force_msvc_runtime` and
  `kataglyphis_check_msvc_runtime`, which replace this repo's `cmake/MsvcRuntime.cmake`. The runtime itself is
  unchanged: `cmake/ProjectOptions.cmake` still chooses it.

### Changed (2026-12-07, the Cargo notice stager's path comes from the hub's `CargoLicenseStager.cmake`)

- `cmake/ThirdPartyNotices.cmake` names the hub's `stage-cargo-licenses.py` through `kataglyphis_cargo_license_stager`
  instead of a copy of its path. The file is the same, and the notices' flags are unchanged.

### Changed (2026-12-07, the log writes through spdlog, the level policy comes from the hub)

- `kataglyphis::log` takes its level names, parse, environment override and release default from the hub's
  `shared/native/log_level.hpp` (asset `log-level-native`). Its default writer and its sink run on spdlog.
  The line format `[accelerantgine:<level>] <text>` is unchanged: `TheDefaultWriterPrintsOneLinePerMessageInTheSameFormat` pins it.
- The hub's levels gain `trace` below `debug`. A debug build now defaults to trace; AccelerANTgine writes no
  trace line, so its output does not change.

### Removed (2026-12-07, EmbedTextFile.cmake is the hub's)

- `cmake/EmbedTextFile.cmake` moved to the hub with `test-embed-text-file.sh` and its four `embed.*` mutations;
  `include(EmbedTextFile)` finds the hub's copy on `CMAKE_MODULE_PATH`.

### Fixed (2026-12-07, a config path that is a device or a folder)

- `load_webrtc_config` opened whatever existed: `con` on Windows or `/dev/zero` blocked it forever, and a
  directory read as empty text, a `ParseError`. It now reads through the hub's `shared/native/file_read.hpp`
  (asset `file-read-native`, from BeschleunigerBallett's fuzz-found guards), so both are `FileNotFound`; the
  GenAI `genai_config.json` reads use it too. `WebRtcConfig.ADirectoryOrADeviceIsFileNotFound` covers it.

### Removed (2026-12-07, the hub keeps a clang-cl suite's PATH)

- `kataglyphis_configure_gtest_discovery` is gone: the hub's `kataglyphis_register_gtest_target` now prepends the
  suite's folder, `bin\`, `lib\` and the compiler's directory through `ENVIRONMENT_MODIFICATION` itself, so the
  three suites call it directly.

### Changed (2026-12-07, the usable CPUs come from the hub)

- `Src/usable_cpus.hpp` is now the hub's `shared/native/usable_cpus.hpp` (asset `usable-cpus-native`), an exact
  copy. `shipped_ort_threads()` takes `process_usable()` from it instead of counting the affinity mask itself.
  The `UsableCpus` suite left with the header: the hub's `test-usable-cpus-native.sh` replays the contract now.
- A shellcheck 0.12 pin flagged four scripts and one workflow: their `grep -q` reads a process substitution, not
  a pipe, and `ci-docs.sh` copies with `cp -R`.

### Fixed (2026-12-07, GLib gets UTF-8 paths on Windows)

- The WebRTC file source and the detector demo's image handed GStreamer `path::string()`, the ANSI code page
  on Windows, where GLib reads UTF-8: a name with characters outside that code page aborted the program,
  since this build has no exceptions. Both take the hub's `shared/native/utf8_path.hpp` (asset
  `utf8-path-native`), which BeschleunigerBallett shares, as do the log's `path_text`, the GenAI model folder
  and the Windows plugin folders.

### Changed (2026-12-07, the install paths are the hub's)

- The program's own folder, the demo model beside it, the Windows plugin isolation and the GStreamer
  registry cache come from the hub's `shared/native/install_paths.hpp` (asset `install-paths-native`), which
  BeschleunigerBallett shares. Four own lookups are gone. A relative `XDG_CACHE_HOME` now counts as unset, as
  the XDG spec says, so the registry goes to `~/.cache/kataglyphis-gstreamer` instead of a folder below the
  working directory. The C ABI does not move.

### Changed (2026-12-05, the README keeps to the family's README rule)

- The README is one paragraph, six highlights, quick start and the documentation table again. Its
  *GPU package candidates* section moves to `docs/source/getting_started.rst` (`#gpu-package-candidates`), and
  four paragraphs (licence notices, log level, Renovate, the docs environment) leave it: each already had a
  page, which the documentation table now links.

### Changed (2026-11-28, the Pester suites run on Linux in CI)

- Linux x64's `pester-linux` job (ed6de55) passed in run 46121177411: 51 cases, 48 pass and 3 skip off Windows, so
  the BACKLOG item "The Pester suites run only on Windows" is done. The same run's commit suite passed the five
  `UsableCpus` replay cases of hub CON304 on gcc and clang.

### Changed (2026-11-28, a C++ mutant that does not compile still counts as caught)

- **The C++ mutation run does not refuse a recipe whose edit breaks the build yet.** `cxx-mutation-test.sh` prints
  the build log and exits 3 for it, but `verify_mutations.py` at the pinned hub grades every non-zero exit as a
  bite: a fixture whose test exits 3 printed `bites` and `OK: every recorded mutation is caught`, exit 0. The
  2026-11-13 entry and the script's comment claimed the refusal; both now say only what the script does. Hub
  b1ccc563b fails such a recipe with `FAIL: <id> -- the mutant does not build (test exit 3)`; `BACKLOG.md` holds
  the pin bump until its preflight is green.

### Fixed (2026-11-28, a hardening gate that cannot run says why)

- **`verify-package-hardening.sh` finds the hub's ELF gate as the rest of `ci-release.sh` does**, through
  `antfrastructure_path`: `ANTFRASTRUCTURE_DIR`, the submodule, then a sibling clone. It named the submodule path
  alone, so a release against a sibling hub ran a file that was not there. When the gate exits without a verdict
  (that missing file, a usage error), each check now fails with the gate's own output and the loop grades the rest;
  before, the empty `grep` ended the script under errexit with no output, and `ci-release.sh` called the packages
  unhardened. A hub without the gate is refused by name. `test-verify-package-hardening.sh` holds both: against the
  old script its two new cases returned 0, as the submodule's gate graded instead, and with only the lookup fixed the
  stub gate's case ended with an empty log; all 18 cases pass with the fix. A gate that exits 0 with no
  `hardening ok` line fails each check the same way, and the case `a hub gate that says nothing` holds it: with
  `check_elf` returning 0 on any silent exit 0, it failed twice, while the 18 cases before it all passed.

### Fixed (2026-11-28, a callback may replace the callbacks)

- **A callback that sets a callback no longer hangs its thread.** `GStreamerPipeline` ran the buffer callback, and
  `WebRTCStreamer` its state and error callbacks, under a plain mutex that the setters lock too: a one-shot frame
  grab that cleared its own callback relocked it, and the streaming or loop thread hung, and `stop()` with it. The
  mutex is recursive now, and each call runs a copy, so the swap cannot free the callback that is still running.
  `create_inference_pipeline()` is refused from inside the buffer callback, as `create_pipeline()` was. Cases:
  `GStreamerPipeline.ACallbackThatReplacesItselfHandsTheNextFramesOn`, the inference call in the pipeline's
  stop-from-callback case, and callbacks that replace themselves in
  `WebRtcStreamer.StopFromInsideACallbackIsRefused`, which stays one case as the one WebRTC skip Windows allows.
  Built with g++ 15 and ASan+UBSan against the host's GStreamer 1.28 (`identity` standing in for `webrtcsink`), the
  old code hung both until the cases aborted, the recursive mutex without the copy was a heap-use-after-free in both,
  and without the new refusal the inference call never returned; all pass with the fix.

### Fixed (2026-11-28, configure() from a WebRTC callback is refused, not the end of the process)

- **`WebRTCStreamer::configure()` is refused from inside a state or error callback**, as `stop()` already was. Both
  callbacks run on the loop thread, and `configure()` tore the old stream down by joining that thread: a join of
  itself, which threw with exceptions off and ended the process, for example in an error callback that reconfigures
  for a fallback server. Both now share one `refuse_from_callback`, and
  `WebRtcStreamer.StopFromInsideACallbackIsRefused` tries `configure()` from the error callback too. Built with g++ 15
  and ASan+UBSan against the host's GStreamer 1.28, with `identity error-after=3` in place of `webrtcsink`, which the
  host lacks, the case aborted (`std::system_error`) without the check and passes with it.

### Fixed (2026-11-28, a config in a folder outside ASCII loads on Windows)

- **`load_inference_config` gives toml++ the path as UTF-8.** It passed `path::string()`, which MSVC converts to
  the ANSI code page, while toml++ reads a narrow path as UTF-8. A valid file below a folder like `Jörg` came back
  as `ParseError`, and a letter the code page lacks (`模型`) threw with exceptions off and ended the process. It
  passes `u8string()` now. The three warnings that name a path (both config loaders' unreadable path, the WebRTC
  factory's fallback) write it through the new `kataglyphis::log::path_text`, UTF-8 on every platform. Built with
  MSVC 14.52 and `/EHs-` on a code page 1252 host, `TomlConfig.AConfigInAFolderWithLettersOutsideAsciiLoads` ended
  the process with `string()` (0xC0000409), failed its assert for a folder of `jörg` alone, and passes with the fix;
  `Log.APathIsWrittenAsUtf8WhateverTheCodePage` ended the process with a `string()` body. The WebRTC case
  `AMissingConfigOutsideAsciiIsNamedInTheFallbackWarning` holds the factory's warning. No case holds the two
  loaders' warnings: MSVC's `exists()` calls a 300-letter folder below `outside_ascii_dir` not found without an error
  code, so no warning is written there, and on Linux `string()` is already UTF-8. The TOML case's load of that path
  is gone, since it passed with `string()` in the warning. The test support's `outside_ascii_dir` spells the folder
  for the TOML, log and WebRTC cases and for the GenAI case.

### Changed (2026-11-28, the shipped thread count honours the cgroup quota)

- **`shipped_ort_threads()` counts the cgroup v2 quota on Linux**, as the hub's `shared/contracts/usable-cpus.json`
  says (hub CON304): the affinity mask, capped by the smallest `cpu.max` from the process's own cgroup up to the root,
  in whole CPUs, at least 1. A container run with `--cpus 3` on an eight-CPU host took seven threads before. The rule
  is `Src/usable_cpus.hpp`; the commit suite's `UsableCpus` cases replay the embedded hub file and walk fake cgroup
  trees. Built on Linux with g++ 15, `-Wconversion -Wsign-conversion -Werror` and ASan+UBSan, the five cases pass, and
  reading only the own cgroup fails the walk case. The Python binding test now bounds the count by the mask's rule, as
  a host quota may lower it. Windows keeps the affinity mask.
- **The Pester suites pass on Linux as well**: the two `WindowsGpuCleanHost` cases that start `cmd.exe` and the GPU
  package fixture, whose `makecab` exists only on Windows, skip off Windows. Under pwsh 7.6 and Pester 6.2.0 on Linux
  48 pass and 3 skip; on Windows all 51 still pass.
  Linux x64's `pester-linux` job runs them in the image through the hub's `Invoke-PesterSuite.ps1` (hub pin
  b224ed005).

### Changed (2026-11-28, the Pester suites speak Pester 6)

- **The 14 suites under `scripts/windows/tests` run under Pester 6.2.0**, the hub's `:latest` copy, and
  `windows-x64.yml` and `submodule-pins.yml` pin it instead of 3.4.0. `Should Be` and its kin take their dashed
  forms. A `Throw` message is a `-like` pattern now, so each keeps its substring match as `*message*`. Block- and
  file-level setup moved into `BeforeAll`, which Pester 5 and 6 run after discovering a file, and what it sets for
  the tests is a `$script:` variable, as in the hub's suites. The two values that decide which tests exist, the
  package verifier's presence and the hub's provider-aware ORT verifier, stay at file level, which discovery runs.
  Locally all 51 tests pass under 6.2.0, six runs in a row; under 3.4.0 the same 51 ran before. The hub's lint
  gate finds no trap and no analyzer warning in the 15 changed files, as before.
- **The package fixture retries an archive a virus scanner still holds.** One run in two failed on
  `candidate.msix ... being used by another process` right after writing it, under either Pester. Opening the
  archive retries a sharing or lock violation for up to 5 s, and nothing else.

- **The GPU package check uses the hub's provider-set assert (hub #364)**: `Test-WindowsGpuPackages.ps1` checks the
  ZIP, MSI and MSIX ORT providers with `Assert-PackageOrtProviderSet` instead of three hand comparisons, and
  `Test-WindowsGpuHub.ps1` asks the pinned hub for it. The hub pin moves to 5f8bc07ae.

- **`Build-Windows.ps1` gives each copied block one owner (hub #364)**: the three workspace CMake builds go through
  `Invoke-WorkspaceCmakeBuild`, the four syncs through `Sync-WorkspaceBuildDir`, coverage and PGO through
  `Invoke-BuildTreeStep`, and the image and package GPU checks through `Invoke-GpuCandidateCheck`. One function each now
  decides the cross build dir, the GStreamer bin default, a path refusal, CPack's installers of one kind and the chain
  wheel the ORT license texts come from. The ASAN_OPTIONS and clang-tidy PATH scopes use the hub's
  `Invoke-WithProcessEnvironment`. Steps, order, arguments and refusal texts are unchanged: a stub run of every step over
  CPU, GPU, cross and refusal cases logs the same 229 calls before and after. The file's duplicate self-pair falls from 24
  to 19 shingles, all of them the Release and MSIX step openings. The suites now pin one CMake call behind the helper,
  the chain wheel for ORT licenses and the installer refusal by running it; `BuildStepHelpers.Tests.ps1` covers the GPU
  package forwarding and the build-tree step's directory.
- **`Src/rusty_code/Cargo.lock` at its newest in-range releases**: lock file maintenance moved cc 1.12.0, find-msvc-tools
  0.1.16, syn 3.0.10, hashbrown 0.17.2 and clap 4.6.10. The crate builds on Linux and on the Windows MSVC host, `cargo
  audit` and `cargo deny` advisories, bans and sources stay clean, and the staged license files keep their texts.
  `unicode-ident` did not move, so its `cargo-license-policy.json` key stands.
- **The docs group takes sphinx-design 0.8.0, myst-parser 5.2.0 and pyyaml 6.0.4, and `uv.lock` its newest in-range
  releases**: `renovate-local.sh --managers pep621,cargo --apply` moved the three pins (myst-parser brings
  mdit-py-plugins 0.7.0) and 15 locked entries, docutils 0.23 and markdown-it-py 4.3.0 among them. lxml 6.2.0, published
  within the hour of the run, waits for the next one. Every rendered page is unchanged; only sphinx-design's stylesheet
  and tab script moved, adding keyboard focus outlines, and the cards and dropdown draw the same pixels.
- **soupsieve 4.1.3 in `uv.lock`**: the docs group reaches soupsieve through beautifulsoup4, and 3.0.4 is in the range of
  GHSA-mmhr-3c5m-f64f (high, polynomial-time denial of service in the descendant combinator, fixed in 4.0.0; Dependabot
  alert #7). `renovate-local.sh --managers pep621 --apply` moved it by lock file maintenance, together with 15 other
  locked entries and three docs pins; only soupsieve's block is kept, the same bytes `uv lock --upgrade-package
  soupsieve` writes. The docs HTML is identical under both versions; the rest waits for the next full Renovate run.
- **`shellcheck-warnings.allow` holds no row**: `run-static-analysis-format.sh` sets the two extension lists the hub's
  `lib/code-quality.sh` reads through a nameref, which shellcheck cannot follow (SC2034). Its empty-set refusals now name
  the list they searched, so shellcheck sees both reads. `test-static-analysis-gates.sh` pins that a header-only `Src/`
  fails naming this project's clang-tidy list, not the hub's default.
- **The x64 cachegrind baseline is re-recorded for the x86-64-v3 CI image**: the hub's `:latest` now builds its ONNX
  Runtime for x86-64-v3 (hub 735c1c36, CON241), so on both x64 keys `BM_OnnxRunInferenceInPlace` runs 45 % fewer
  instructions and `BM_DetectFrame` 4.7 % fewer, and the gate fails a move in either direction (hub develop-red #409).
  `BM_PreprocessFrame`, which is this repo's own code, is unchanged. `x64-clang` and `x64-gcc` come from five develop
  runs each, every spread under 0.5 %; the arm64 keys are unchanged. Fewer instructions is not that much less time,
  because each AVX2 instruction does more work.
- **The GPU candidate waits for its upload to be listed before it downloads it by ID**: the AMD candidate's ~320 MB
  archive was finalized, yet the download right after it found only the run's other artifacts, in two of three runs
  (`None of the provided artifact IDs were found`, hub develop-red #275). A 90 s wait sits before the download; the
  producer-proof wiring test and `gpu-candidate.upload-listing-wait` pin it. The check after it still fails on a
  missing archive.

### Fixed

- The fuzz preset builds without the project's hardening. `_FORTIFY_SOURCE=3` is not made for AddressSanitizer, which
  FuzzTest's engine brings, and since hardening became the default `PreprocessFuzz` ended while it loaded its corpus.
- The arm64 instruction-count baselines come from five runs of the hardened build. `BM_PreprocessFrame` costs 63 %
  (GCC) and 68 % (Clang) more instructions with hardening; the other two benches moved by less than 0.3 %.

## [0.0.4] - 2026-11-26

- **The AMD clean-host check reads the engine's current refusal**: since 783eff5 the engine reports `MIGraphX from
  <module> cannot run: ...`, while `check-clean-host-inference.sh` still waited for `failed to register`, so the AMD
  package's startup job failed although the package refused MIGraphX correctly on a host without an AMD runtime.
- **A lane part fails when one of its steps fails.** `run_gate` runs a part inside `||`, where Bash's errexit is
  off, so a failed `ci-build-and-test.sh` (a model download that timed out, release dry run 45875725132) reported
  `build-test: ok` without running ctest; coverage then read 0 % and the skip gate found no report. Every step of
  `part_build_test` and `part_docs` now returns its status, held by `test-ci-run-all-parts.sh`.
- **The GPU candidates' ORT profile suite runs again** (ANTfrastructure 2a27d96f): the hub's `test_verify_ort_profile.py`
  imports its fixture under `python3 -I`, which this repo's GPU lanes use.
- **The Windows lanes build again, and the setups compress with zlib** (ANTfrastructure CON302). The hub's
  `ort_plugin_eps.hpp` reads the environment with `GetEnvironmentVariableW`, since clang-cl's `-Werror` failed on
  the deprecated `_wgetenv`; the hub's CPack rule sets `CPACK_NSIS_COMPRESSOR` to zlib, so the setup no longer
  carries NSIS's CPL-1.0 LZMA stub (the x64 setup of run 45809448365 reads `Method = Deflate`).

- **AMD's MIGraphX plugin registers through the hub's shared policy** (ANTfrastructure CON231). The exact
  `Src/ort_plugin_eps.hpp` decides the module path and owns the registration in one `PluginRegistry` on the
  engine's kept environment; a registration another library of the process made is still used
  (`reuse_existing`). Changed: an `ORT_AMDGPU_EP_ROOT` without the module now fails instead of falling back,
  and the bundled module is looked for beside the real ONNX Runtime file. On the RX 9070 XT the demo
  detector runs on `MIGraphX` with detector parity against the CPU.

### Fixed (2026-11-24, the docs match the tree)

- README, AGENTS.md, BACKLOG and the Sphinx pages say what the tree does: five C++ suites, the real submodule
  list, Rust in every build, six Windows test plugins, the module list, the shared `build/` directory, the hardened
  presets, the part order and the recorded hub pin's GPU packaging APIs. The local build-and-test recipes fetch the
  model before ctest. AGENTS.md states the `-Werror` rule and how to lower a warning-census row. The changelog no
  longer names the test host.

### Changed (2026-11-24, a warning in a product target is an error)

- The library, `AccelerANTgine_cli` and `AccelerANTgine_demo` compile with `-Werror` (`/WX` under clang-cl), the last
  of ANTfrastructure CON295 (c)'s three steps: their own warnings went to zero in b96099a4, as the census proved on
  both x64 lanes. CMake builds an imported module's BMI with the importing target's flags, so two warnings that are
  the dependencies' own stay warnings: GCC's `-Wexpose-global-module-tu-local` and `-Wtemplate-names-tu-local` in
  nlohmann's module and clang's `-Wnullability-extension` in Abseil's headers. Abseil is a SYSTEM dependency for GCC
  and clang, whose `-Wpedantic` and conversion warnings in its headers stopped the CLI under GCC, but not under
  clang-cl, which then misparses its `function_ref.h`. Tests, fuzzers and dependencies keep their warnings and the census; nlohmann's module,
  abseil, FUZZTEST and nanobind warn in their own targets, which this does not touch.

### Fixed (2026-11-23, the own compiler warnings, before warnings become errors)

- The warnings the census held are fixed, as the owner chose for ANTfrastructure CON295 (c) step 3 (fix first, then
  `-Werror` for the product targets): explicit float and size casts in `yolo_math.cpp` and `yolo_detector.cpp` (the
  values are unchanged), `TextGenerator::Impl::load`'s locals no longer shadow its members, `cli_main.cpp` spells a
  UTF-8 path as `std::u8string` instead of the deprecated `u8path`, every `ElementLocation` field is initialised,
  and `gstreamer_runtime.ixx` takes GStreamer's element type from `gstreamer_element_fwd.h`, as a global module
  fragment may only hold what it includes. Abseil's `ABSL_FLAG` (`__COUNTER__`, a C2y extension to clang) and the
  fuzz build's Abseil lock shim (deprecated pointer guards it wraps on purpose) are silenced where they are used.
  The census keeps one row per lane: a doxygen note on `Test/fuzz/config_fuzz.cpp`.

### Changed (2026-11-23, the x64 lanes hold their compiler warnings)

- The x64 gcc and clang lanes run the hub's warning census (ANTfrastructure CON295 (c) step 2): `ci-build-and-test.sh`
  tees both builds (the TSan one too) into `build/build.log`, and `ci-run-all.sh --part build-test` grades it against
  `scripts/linux/warning-census.txt`. Its rows come from run 45205683084: 16 own warnings over nine flags with GCC, 52
  with clang, `-Wc2y-extensions` (22) and `-Wdeprecated-declarations` (13) the largest. A new warning fails the lane,
  and so does a fixed one until its row is lowered. The ANTfrastructure pin moves to the hub commit with the census.

### Changed (2026-11-23, the static lane reports IWYU on the plain units)

- `run-static-analysis-format.sh` runs the hub's IWYU report (ANTfrastructure CON295 (a)): the image's
  include-what-you-use reads no unit that declares or imports a module, so `code_quality_find_iwyu_files` lists the
  plain units of `Src` and `Test` (7 today: five C++ and two C units) and `code_quality_run_iwyu` writes `logs/code-quality/iwyu.txt`.
  Suggestions stay green; a unit IWYU could not read fails the `iwyu` gate. The ANTfrastructure pin moves to the hub
  commit with the two helpers.

### Changed (2026-11-23, ModelANT's full-size frames and raw heads replay here)

- The ModelANT pin moves to f845b60, whose `inference-v1.json` adds `digest_cases` and `raw_decode` (ANTfrastructure
  CON288 (e)). `MatchesTheFullSizeFramesOfTheSharedModelAntContract` builds each frame as its strided buffer, padding
  and offset included, runs `preprocess_frame` and matches the tensor's samples and SHA-256 bit for bit
  (`Test/common/kataglyphis_sha256.h`, checked against the FIPS examples). `MatchesTheRawHeadCasesOfTheSharedModelAntContract`
  feeds each raw-head case to `decode_detections` and matches classes, scores and boxes in score order.
- `apply_nms` sorts stably, so of two boxes with one score the lower candidate stays first, as owner decision D6
  fixes; `std::ranges::sort` gave no such order.

### Changed (2026-11-23, the fixture's refusals before GenAI runs)

- The hub pin moves to 7b1e32d2 (ANTfrastructure CON288 (c), owner D7). `valid_messages` refuses a role outside system,
  user, assistant and tool and `valid_options` a NaN or infinite `temperature` or `top_p` (a NUL byte was refused
  already); `generate` refuses a prompt plus budget past the model's `context_length` as the new
  `TextGenError::ContextLengthExceeded`, C status `KATAGLYPHIS_TEXT_CONTEXT_LENGTH_EXCEEDED` (11), before decoding on
  either path. The C++ and Python fixture replays pass `temperature`, the hub's `"NaN"` as a NaN, and `stop`, and know
  the new kind.

### Fixed (2026-11-23, the clang-cl fuzz harness traps on undefined behaviour)

- The arm64 cross build of run 44976751830 failed to link `fuzzTestSuite.exe`: without ASan, a UBSan object asks for
  `clang_rt.ubsan_standalone.lib`, which arm64's LLVM does not ship, and /MD has no UBSan runtime of its own. The
  harness now compiles with `-fsanitize-trap=undefined` beside `-fno-sanitize=address`, the hub's rule for clang-cl
  without ASan: every UBSan check stays on and ends the run on a trap, with no runtime to link.

### Changed (2026-11-22, the Linux lane runs one step per part)

- `ci-run-all.sh --part build-test|coverage|static|bench|python|skips|release|docs` runs one part through the hub's
  `run_gate`, and `all`, the default, runs them in order and skips the rest after a failed build. The Linux lane has a
  step per part instead of one container run, each later one under `!cancelled()` and the build step's outcome: a
  red part names itself on GitHub (hub CON293), and coverage, static analysis, the benchmarks, the skip gate, the
  packages and the docs still run after one of them failed. The Cargo home moves to the workspace's `.cache/cargo`, so
  it outlasts each part's container. `perfTestSuite` runs inside `capture_crash`, which takes the command to rerun, so
  a signal death leaves its core and backtrace as a profiled workload's does. `test-junit-skip-gate.sh` checks that the
  lane runs the skip-gate part, and `test-ci-value-options.sh` reads `--part`. BACKLOG step 10.

### Changed (2026-11-22, the Windows suites skip exactly seven tests)

- The test runs stage `gstplayback` and `gstwebrtc` beside the four plugins they had, which brings back
  `VideoDetectorPipeline.AFactoryWithOnlyAPathTakesTheLayoutTheModelNames` (decodebin) and
  `WebRtcStreamer.ConfigureRejectsIncompleteSettings` (webrtcbin). The staged manifest gives the commit
  suites, Release and arm64's Debug, the hub's `allowed_skips` (CON292) with the seven tests left: six need
  `webrtcsink`, which the Windows image lacks, and the bundled GStreamer names its own scanner. The compile
  and fuzz suites allow none. A skip off the list, or a listed test that runs, now fails the lane (owner D2);
  before, nine tests skipped unremarked in every Windows run.

### Changed (2026-11-22, the clang-cl fuzz harness keeps UBSan)

- On clang-cl the fuzz suite drops only ASan (`-fno-sanitize=address`), no longer UBSan as well. absl's
  swisstable layout follows ASan alone, which clang-cl leaves off absl and FuzzTest; the Debug product code
  is built with `/fsanitize=address -fsanitize=undefined`, so the harness now shares its UBSan checks.

### Changed (2026-11-22, one Windows perf run per configuration, with its model required)

- `Build-Windows.ps1` no longer runs the perf suite inside the build container: no model is fetched there
  before the Release step, so `BM_DetectFrame`, `BM_VideoPipelineKeepsUp` and `BM_SessionCreate` skipped
  on every run (x64 job 136175616225). The host Profile run in `Start-Windows.ps1` and the staged Release
  suites, on the x64 host and on windows-11-arm, set `KATAGLYPHIS_REQUIRE_MODEL=1` around the run alone,
  so a missing model, GenAI or ORT load fails them instead of skipping; CMake reads the same variable for
  an `llm.lock` Windows never fetches, so the lane never sets it for longer.

### Changed (2026-11-22, the clang-cl presets harden, and a PE gate proves it)

- The hidden `windows-clangcl` preset sets `myproject_ENABLE_HARDENING`, so every clang-cl build compiles with `/sdl
  /guard:cf` and links with `/NXCOMPAT /DYNAMICBASE /guard:cf` (`/CETCOMPAT` on x64), the hub's MSVC flags since
  CON290. `Build-Windows.ps1` grades `AccelerANTgine.exe`, `AccelerANTgine_demo.exe` and `AccelerANTgine.dll` with the
  hub's `Assert-PeHardening` (CON294's PE twin): each must carry DYNAMIC_BASE, NX_COMPAT, HIGH_ENTROPY_VA and the CFG
  bit. The hub pin moves to 747e7b9a for it.

### Fixed (2026-11-21, the XNNPACK golden on arm64)

- `Golden.XnnpackMatchesCpu` allows 2e-4 of the frame between XNNPACK and the CPU provider, up from 1e-4: on arm64
  XNNPACK's kernels differ by 1.04e-4 on ModelANT's lossless photo, the same in the GCC and the Clang job (run
  44944036784), the first arm64 run since the 2026-11-19 re-record. That is 0.13 px of a 1280-wide frame; 2e-4 stays
  under a third of a pixel.

### Changed (2026-11-21, the hub's Linux hardening and ELF gate; hub pin 8912128d)

- The hub pin moves from d3661575 to 8912128d: CON293's gate annotations, CON292's exact skip list in the staged
  runner (unused here until the Windows round), CON294's Linux flags and ELF gate, and the fixes after them.
  `Hardening.cmake` now gives PIE and `-z relro -z now`, so `myproject_enable_linux_release_hardening` keeps only the
  dependency flags; `verify-package-hardening.sh` grades each packaged ELF through the hub's `verify-elf-hardening.sh`,
  which also requires a `GNU_RELRO` segment, under this repo's package labels.

### Changed (2026-11-21, the bridge's C++ is compiled once)

- `Src/rusty_code/build.rs` is gone: its `cxx_build` compiled the bridge's C++ a second time, into the staticlib, while
  `corrosion_add_cxxbridge` already builds `rusty_bridge`, which reaches every consumer of `rusty_code` (the commit
  suite includes `rusty_bridge/lib.h` through it). The crate's direct `cxx-build` dependency goes with it; `cxx`
  itself still needs it.

### Fixed (2026-11-21, the scanner death test on riscv64)

- `GStreamerRuntime.TheScannerFailureIsSeenWhicheverClassInitialisesFirst` sets `GST_REGISTRY_FORK=yes` in its child.
  The riscv64 lane sets it to `no` (the hub's `riscv64-cross.sh`), so GStreamer scanned in process and never started
  the broken scanner the case needs; the first riscv64 run since the test came (44920564310) failed on it.

### Fixed (2026-11-21, the filesystem row catches the iterator declaration and leaves current_path(ec))

- The `throwing_filesystem_calls` row of `quality-report.toml` read `current_path(ec)`, the non-throwing getter, as a
  throwing one-argument call, and missed `recursive_directory_iterator it(root)`; it now catches the one-argument
  throwing overloads, the iterator declaration and a bare `current_path()`, as the hub's recipe and
  BeschleunigerBallett's row do. `test-pattern-limits.sh` plants both kinds, and a recipe proves the limit.

### Changed (2026-11-21, a failed docs build keeps the packages; the external link check weekly)

- The Linux lane builds the docs after the packages, and its uploads run after a failed build when their files exist
  (on success an empty upload still fails), so a red docs build no longer costs a run its packages and wheels. A push
  builds HTML only; `docs-linkcheck.yml` runs Sphinx's external link check every Monday and by hand (owner D6), as
  external 403s had held back the packages of six develop runs. The wheel upload step names no Python version, which
  had gone stale at cp314.

### Changed (2026-11-21, one version)

- The wheel's version is `CMakeLists.txt`'s `project()` `VERSION`, read by scikit-build-core's regex provider with
  the pattern of the hub's `Get-PackageVersion`; `pyproject.toml` states none of its own, and `uv.lock` is relocked.
  The MSIX asks for its version with `-Required`, so a missing one fails instead of stamping 0.0.1.0.
  `test-version-single-source.sh` in the lint gates holds the wheel's reading to the hub's `version_util.sh`, and two
  lane recipes prove it fails.

### Changed (2026-11-21, least privilege in CI)

- The Linux x64, arm64 and riscv64 lanes grant read only by default; their build jobs ask for their own packages and
  cache grants, and `reusable-linux.yml` reads only for any job without one, as BeschleunigerBallett does. The fuzz
  and C++ mutation containers run without `--privileged`; the build container keeps it until the lane split, as
  flatpak-builder needs bubblewrap. The TSan run adds `second_deadlock_stack=1`, so a lock-order report shows both
  locks' stacks.

### Changed (2026-11-21, the Rust crate builds from its lockfile)

- `corrosion_import_crate` passes `LOCKED`: a build takes `Src/rusty_code/Cargo.lock`'s versions or fails, and never
  resolves a newer `cxx` on the day, as BeschleunigerBallett imports its bridge.

### Changed (2026-11-21, a logged critical, a skip under QEMU or a failed benchmark fails the run)

- Every Linux ctest run (Debug, the second pass, TSan, riscv64) passes the hub's `--fail-on-log-pattern
  '[A-Za-z0-9-]+-CRITICAL \*\*'` (hub d3661575): a test that passes while it logs a GLib or GStreamer critical fails
  the run. riscv64 also refuses a skip (`--fail-on-skipped .`); none happens under QEMU today.
- The perf suite returns 1 when a benchmark fails once its inputs are there (an inference that errors, a pipeline that
  stops: ten paths). `SkipWithError` alone exits 0, so such a failure only dropped the benchmark from `results.json`.
  A missing model still skips unless `KATAGLYPHIS_REQUIRE_MODEL=1`. The unused `benchmark_main` link is gone.

### Fixed (2026-11-21, a path the system refuses is not found, not an abort)

- The three throwing `std::filesystem` calls in `config_loader.cpp`, `toml_config.cpp` and `webrtc_streamer.cpp` take
  their `std::error_code` overloads. Built without exceptions, an OS error other than not-found aborted the process:
  a 300-byte path component gives ENAMETOOLONG even as root. Such a path is now not found, with the OS message
  logged; both config suites test it, and the `throwing_filesystem_calls` pattern row (max 0) fails the lint gates on
  a new throwing call in `Src/`.

### Fixed (2026-11-21, deep TOML nesting and a lone GStreamer element)

- tomlplusplus refuses nesting deeper than 32 levels (`TOML_MAX_NESTED_VALUES=32`, its default 128). The first
  scheduled-length fuzz run (44905060037, 5 minutes a target) drove `ParseInferenceConfigNeverCrashes` past FuzzTest's
  stack limit with 89 nested arrays: the parser recurses once per level, about 1.5 KiB a level instrumented, so a
  crafted config could exhaust a small thread stack. The input is a seed now, and a commit test holds that 40 levels
  are a `ParseError`.
- A pipeline description of one element comes back from `gst_parse_launch` without a pipeline, and so without a bus;
  `parse_launch` now puts it into its own pipeline. `set_bus_handler` had hung its handler on NULL: two
  GStreamer-CRITICAL lines a time, 444 per Linux ctest pass, from the test helper that probes elements one by one, and
  a lone element's failure was never reported. A test holds that a lone `filesrc` reports why it failed (b318e76).

### Changed (2026-11-20, the quality queue's real duplicates)

- `scripts/linux/lib/signalling.sh` starts and stops the local WebRTC signalling server for `cli_stream_status_test.sh`,
  `check-package-fresh-registry.sh` and `ci-profile-bench.sh`, which each carried the same start loop and stop.
- `test-ort-chain-proof.sh` has one `verdict_of` for its ORT and GenAI cases instead of two copies.
- `MediaRuntimeReuse.Tests.ps1`'s two image tests share their setup in one `Context`.
- `code-dupes.allow` keeps `Build-Windows.ps1`'s two build steps, which share the step frame and no logic.

### Changed (2026-11-20, the text suites replay the hub's fixture cases)

- `Test/commit/text_generation_test.cpp` and `Test/python/test_text_generation.py` replay every case of the hub tiny
  model's `fixture.json` (pin `14ea0aaf`, ANTfrastructure CON237), the list OxidANT and OrchestrANT replay too: the two
  schemas that are no object give `InvalidOptions`, the object the grammar compiler refuses gives `GenerationFailed`.

### Changed (2026-11-19, the golden test reads ModelANT's lossless photo)
- `Test/golden` decodes ModelANT's `contracts/fixtures/two_cats.png` (pin `bd4094a`) with `pngdec`, the pixels
  OxidANT's and OrchestrANT's golden tests read too (ANTfrastructure CON234). Through `jpegdec` and `videoconvert`
  the second cat had scored 0.721; on the PNG it scores 0.564, as OrchestrANT's OpenCV run of the JPEG always did.
  `two_cats_cpu.json` is re-recorded by the demo, whose `--detector-image` takes a PNG now (`decodebin`; a JPEG still
  goes to `jpegdec`). All four golden tests pass on a Raspberry Pi 5.

### Fixed (2026-11-19, the docs linkcheck passes on a hosted runner)
- `www.doxygen.nl` answers 403 to GitHub's runners and 200 to a browser, so the Linux docs linkcheck failed on 43e8182;
  `linkcheck_ignore` takes it beside sourceforge.io.

### Added (2026-11-18, a direct stdout diagnostic in `Src/` fails the lint gates)

- AGENTS.md's rule "never a direct `g_print`, `printf` or `std::cout` diagnostic in `Src/`" held by habit.
  `quality-report.toml`'s `direct_stdout_diagnostics` row carries `max = 0`, so the hub's pattern-limits gate
  (ANTfrastructure CON245, on the hub pin `ea0ba4b3`) fails such a line and names it. The CLI and demo front ends
  (`cli_main.cpp`, `inference_demo.cpp`, `demo_*`) print their output and are outside the row.
  `scripts/linux/tests/test-pattern-limits.sh` plants each call; recipe `lint.direct-stdout-limit`.

### Changed (2026-11-18, the fuzz corpus is bounded by coverage)

- `scripts/linux/ci-fuzz.sh` minimises each target's corpus after its run with FuzzTest's
  `FUZZTEST_MINIMIZE_TESTSUITE_DIR`, keeping only inputs that add coverage: 470 inputs after 30 s on the Pi became 271
  in 1 s. The cached corpus no longer grows with every run; a minimisation that fails keeps the corpus and warns.

### Added (2026-11-18, a perf-host baseline for the Raspberry Pi 5)

- `perf/baseline-cortex-a76.json`: the perf-host latency baseline of a Raspberry Pi 5 (Cortex-A76, all four CPUs),
  recorded at night on a quiet host with the text thread rule; every collected metric's spread was under 5 %.
  DNNL is not collected there, as the aarch64 chain ONNX Runtime does not carry it.

### Changed (2026-11-17, perf-host's text model takes the text thread rule)

- `scripts/linux/perf-host.sh setup` copies the text model with `genai-model-threads.py --threads text` (half the
  ORT pool, 1 to 4) instead of a fixed 7, so a baseline times what ships and a 4-CPU host is not oversubscribed.
  The hub pin moves to 47eac65c for that flag. Text figures in an older baseline are not comparable until it is
  re-recorded.

### Added (2026-11-17, the perf suite prints its stack when it dies)
- `perfTestSuite` prints a `backtrace_symbols_fd` stack on SIGSEGV, SIGBUS and SIGABRT on Linux: since d47f9d1 the gcc
  x64 profile job dies on a signal after `BM_SessionCreate`, the image has no gdb, and the suite leaves no core,
  so CI said nothing about where. arm64 gcc runs the whole suite cleanly.
- Its first stack put the crash in `TextGenerator::Impl::load`, in this library's own code: d47f9d1's thread
  overlay built a nested initializer-list `nlohmann::json`, and the gcc x64 builds (Debug with ASan and the
  profile Release) died there in the perf suite. The overlay is formatted text now, and the model's own count is
  read with `value(json_pointer, default)` as `context_length` reads its key.

### Fixed (2026-11-17, tomlplusplus to upstream master for a parser abort the fuzzer found)
- `third_party/tomlplusplus` moves from 1e8829b to upstream master c38c9b9 (owner decision): the coverage-guided fuzz
  run found that the inference config `w=[[}N` makes the parser fail its own `!is_value_terminator(*cp)` assertion,
  an abort in a debug build and an unchecked assumption under `NDEBUG`; upstream fixed it in PR #321 (2026-11-01),
  in no release yet. `ParseInferenceConfigNeverCrashes` keeps the input as a seed; 280 tests and two minutes of
  fuzzing that property pass on the new parser.

### Changed (2026-11-17, a text model's decoder follows the text thread rule)
- `TextGenerator::initialize` holds the GenAI decoder to half the ORT thread rule, 1 to 4 intra-op threads, through
  `OgaConfigOverlay`, where GenAI's own default ignored the affinity mask (hub CON218). Owner decision on a Pi 5
  measurement: beside the DEIM detector (417 ms alone) one text thread cost it 36-44 %, the detector's rule of
  three 87 %, and one thread also answered fastest (2.7 s for 200 tokens against 3.2-3.4 s). A model whose
  `genai_config.json` sets its own count keeps it, and a GenAI without the overlay keeps its default.
  `text_intra_op_threads()` says which applies; a test holds both.

### Added (2026-11-17, coverage-guided fuzzing before every release)
- `KATAGLYPHIS_FUZZING_MODE` and the preset `linux-fuzz-clang` build the fuzz suite in FuzzTest's fuzzing mode, its
  ASan and coverage over every target and the project's sanitizers off; it no longer recurses on arm64.
  `scripts/linux/ci-fuzz.sh` fuzzes each target for a given time with a kept corpus per target, and `fuzz.yml` runs
  it by hand and as a gate in `release.yml`, so a finding stops the release (owner decision).
- Its first run found a wrong property: `MismatchedShapesAreInvalidOutputShape` asked corner rows for confidence
  order, which the shared ModelANT contract does not give an end-to-end model's rows. The property now asks it of
  the suppressed layouts only.
- The first run in CI found a second wrong property: `ParseInferenceConfigNeverCrashes` allowed only `ParseError`,
  but `input_width=0.0`, a float where a count belongs, is rightly `InvalidValue`. It allows both now and keeps the
  input as a seed. Every target then fuzzed a minute on the Pi without a finding.

### Removed (2026-11-17, `reconnection_timeout_ms`, which nothing used)
- `WebRTCConfig::reconnection_timeout_ms` and its Python property are gone: the streamer never reconnected, and a
  restarted signalling server ends it with exit 1 for the service manager to restart (owner decision; getting
  started says so). A config that still has `reconnectionTimeoutMs` parses, the key ignored, which a test holds.

### Changed (2026-11-17, one owner for GStreamer, and an Error that stays)
- `GStreamerPipeline` and `WebRTCStreamer` no longer keep their own "GStreamer is initialised" flags, `gst_deinit`
  calls and `gst_parse_launch` copies: the internal module `kataglyphis.gstreamer_runtime` initialises once,
  watches the plugin scanner for both (so `WebRTCStreamer::plugin_scanner_failed()` sees a failure whichever class
  initialised), parses every pipeline and counts the live ones.
- **API:** `GStreamerPipeline::deinitialize_gstreamer()` and `WebRTCStreamer::deinitialize()` return `bool`: false
  while a pipeline lives or before initialisation. After a deinit, initialising again fails with
  `InitializationFailed` instead of running `gst_init` a second time, which GStreamer does not support.
- `WebRTCStreamer`'s `Error` state stays until `stop()` or `configure()`; a late PLAYING from the bus no longer
  overwrites it, so the CLI's own failure latch is deleted and `wait_for_stream` reads the state.
- Tests: `AStartWithoutASignallingServerEndsInAnErrorThatStaysUntilStop` replaces the check that tolerated the
  overwrite, and `GStreamerRuntime.DeinitialiseWithALivePipelineIsRefused`, `InitialiseAfterDeinitialiseFails`
  and `TheScannerFailureIsSeenWhicheverClassInitialisesFirst` run each in a child process. ctest 278.

### Changed (2026-11-16, all four instruction-count entries hold the in-place inference call)
- `perf/cachegrind-baseline.json` re-records `x64-clang` and `x64-gcc` from six green runs and `arm64-clang` and
  `arm64-gcc` from five (`--summarize`), now with `BM_OnnxRunInferenceInPlace` (2.71 M instructions on x64, 2.48 M on
  arm64, spread at most 0.61 %). `BM_DetectFrame` and `BM_PreprocessFrame` moved under 0.01 %.
- With `--require-baseline`, which the x64 and arm64 lanes pass, a benchmark an entry lacks now fails like a missing
  key; without it, it still warns. The tool test covers both.

### Removed (2026-11-16, nine error values nothing returned)
- `WebRTCError` loses `SignallingConnectionFailed`, `NegotiationFailed`, `LibcameraNotAvailable`,
  `EncoderNotAvailable` and `Timeout`, and `GStreamerError` loses `LinkFailed`, `CapsNegotiationFailed`,
  `InvalidParameter` and `ResourceNotFound` (owner decision). The values left keep their numbers, now written out,
  because the CLI and the demo print errors as integers; `names_of` in the test support skips the gaps. The numeric
  contract test pins the new ends. `OnnxError::MemoryAllocationError` stays, unreturned, so the Python binding's
  codes from 8 on keep their numbers.

### Added (2026-11-16, the instruction-count gate counts the detector's inference call)
- `BM_OnnxRunInferenceInPlace` runs `run_inference_in_place` on one 3x640x640 Relu frame at one ORT thread (2.0 ms
  on the Pi beside 3.1 ms for the copying `BM_OnnxRunInference`), and `perf-cachegrind.py` counts it with the other
  two. Until the baseline entries hold it, a missing benchmark is recorded with a `::warning`, which a test holds.
  Both Relu benchmarks build their model through one helper; clang-tidy counts unchanged.

### Changed (2026-11-16, the instruction-count gate guards arm64 too)
- `perf/cachegrind-baseline.json` has `arm64-clang` and `arm64-gcc` entries, each the median of five green
  `[ci arm64]` runs of the same commit on Neoverse-N2 (`--summarize`, spread under 2e-5), and
  `ci-profile-bench.sh` passes `--require-baseline` on arm64 as on x64, so a lost arm64 entry fails the lane.

### Changed (2026-11-16, the detector's three jobs in three units, and a listed source set)
- `Src/yolo_detector.cpp` (978 lines) is three implementation units of `kataglyphis.yolo_detector`, with no flag
  change: `yolo_math.cpp` (the COCO names, preprocessing, decoding, suppression), `yolo_detector.cpp` (the ORT-backed
  detector and its model checks) and `video_detector_pipeline.cpp` (the pipeline, its launch lines and factories).
  `Src/CMakeLists.txt` lists every source and module instead of globbing, so the `rusty_code/target` filter and the
  `main()` exclusions are gone; leaving `yolo_math.cpp` out failed the link with undefined references, as wanted. The
  twelve `cxx-mutations.json` recipes on the old file point at the unit that holds their text. ctest 275, clang-tidy
  counts unchanged.

### Changed (2026-11-16, the instruction-count gate fails a speed-up it has not recorded)
- `perf-cachegrind.py`'s `check()` fails a count under its baseline by more than the allowance too ("under", with
  "re-record the baseline from five runs"), so a gain is kept in `perf/cachegrind-baseline.json` and cannot be lost
  again unseen. Both x64 entries are re-recorded from six green runs each (`--summarize`): `BM_PreprocessFrame` had
  dropped from 11.8 M to 5.6 M instructions on clang and from 10.6 M to 6.4 M on gcc since `preprocess_frame_into`,
  under a ceiling nobody lowered; `BM_DetectFrame` moved 0.7 %. A test for both bands and the mutation recipes
  `perf-cachegrind.no-ceiling` and `no-floor`; `AGENTS.md` section 5 says so.

### Added (2026-11-16, a benchmark asks whether the detector keeps up with a camera)
- `BM_VideoPipelineKeepsUp` runs the DEIM model behind a live 30 fps `videotestsrc` and the camera's leaky tail for two
  seconds and reports `frames_per_second`, from the first frame's timestamp to the last so the model's load does not
  dilute it, and `dropped_share` from `VideoDetectorPipeline::stats()`. Both go to `bench-history`, ungated like every
  wall-time figure; the cachegrind gate keeps its two benchmarks. On a Pi 5 (profile build, 640x480): 2.5 frames per
  second, 92 % dropped. Python binds no video pipeline, so its counters stay C++.

### Changed (2026-11-16, each cause has its own error value)
- `OnnxError` appends `PipelineParseFailed`, `MediaInitFailed` and `StreamBroken`, so every value before keeps its
  number (owner decision). `VideoDetectorPipeline::initialize` answers `MediaInitFailed` when GStreamer does not start
  and `PipelineParseFailed` for a launch line that does not parse, both `SessionCreationFailed` before;
  `detect_from_gstreamer` answers `StreamBroken` for a failed element, which shared `InputAllocationFailed` with a
  pipeline without a sink. Python binds the three; tests for the broken stream and the unparsable line, the names
  test counts twenty values, `docs/source/inference_preprocessing.rst` lists them. ctest 275, both wheels green.

### Fixed (2026-11-16, a failed GStreamer init says why)
- `GStreamerPipeline::initialize_gstreamer` freed GLib's message unread when `gst_init_check` failed; it logs it now,
  so both causes behind a video pipeline's `SessionCreationFailed` (the init and a launch line that does not parse)
  name their reason in the log.

### Added (2026-11-16, the text generator says why, in C, C++ and Python)
- `TextGenerator::last_error()` keeps GenAI's own words for the last failed initialize or generate (such as
  `config: Error opening .../genai_config.json`); Python's `RuntimeError` carries them behind the fixed sentence and
  `TextGenerator.last_error()` reads them. The C API appends `kataglyphis_text_last_error()`, the calling thread's
  last reason, valid until its next call, since a failed create leaves no handle to ask; the functions before it keep
  their order. The public `initialize` and `generate` keep the lock and call `Impl::load` and `Impl::run`, which hold
  the old bodies. Tests in `c_api_test.cpp` and `test_text_generation.py`; ctest 273, both wheels green, clang-tidy
  counts unchanged.

### Added (2026-11-16, a failed model load says why)
- `OnnxInferenceEngine::last_error()` and `YoloDetector::last_error()` keep why the last initialize failed: ONNX
  Runtime's own words for a model that does not load, the provider's reason, or which config check refused it; the
  provider reason still comes from `provider_error()` too. Python raises `OnnxRuntimeError`, a `RuntimeError`
  subclass, whose `.code` is the `OnnxError` and whose `.reason` and text carry those words
  (`initialize failed: ModelLoadFailed: <ONNX Runtime's message>`); a call without words keeps the old text. Test
  `test_a_failed_load_carries_its_code_and_onnx_runtimes_reason`; both wheels pass 37 tests, 273 ctest tests.

### Fixed (2026-11-16, the slow-detector test on the TSan lane)
- `YoloDetector.ASlowDetectorSeesTheNewestFrame` stopped its lossless file run after eight detections, which on the
  slower TSan build came before the twelfth frame (run 43782842473: 11 of 12). A finite source now runs to its end;
  the live source still stops a few frames past the slow ones.

### Fixed (2026-11-15, a WebRTC callback that stops its streamer no longer ends the process)
- `WebRTCStreamer::stop()` called from a state or error callback, which run on the loop thread `stop()` joins, joined
  itself and, with `-fno-exceptions`, ended the process; it now refuses with one log line and `StateChangeFailed`.
  `request_stop()` is safe from any thread and sends the end of stream, after which the state turns `Disconnected` and
  the owner's `stop()` tears down. Test `WebRtcStreamer.StopFromInsideACallbackIsRefused` on a stream that fails
  without a signalling server; clang-tidy counts unchanged. All three classes now share the rule.

### Added (2026-11-15, the rest of the engine in Python)
- `OnnxInferenceEngine` binds `get_custom_metadata`, `provider_error`, `applied_intra_op_num_threads` and
  `end_profiling`, which ends what `SessionConfig.profiling_prefix` started and returns the JSON file; `YoloDetector`
  binds `output_layout()` and `applied_intra_op_num_threads()`. Every bound struct (`BoundingBox`, `DetectionResult`,
  both model configs and the five WebRTC config structs) now has a structured binding of its exact field count in
  the bindings. Tests for the engine's figures and profile and the detector's layout; both wheels pass 36 tests.

### Added (2026-11-15, Python reads camera frames itself)
- `YoloDetector.detect_frame(image)` and `preprocess_frame(image, width, height, mode)` take an RGB or RGBA uint8
  height x width x channels array, so a Python caller no longer writes the ModelANT contract's resize and
  normalisation by hand; a BGR array is refused with a hint to convert it. `FramePreprocessMode` is bound, and
  `YoloConfig` shows `preprocess_mode`, `intra_op_num_threads`, `inter_op_num_threads` and `labels`, `SessionConfig`
  `profiling_prefix`. The bindings hold a structured binding of both configs' exact field counts, so a new C++ field
  stops the build until someone decides about Python, and `test_the_bound_configs_show_every_field` lists the names.
  `_core.pyi` is the built stub; both wheels pass 34 tests on a Pi 5.

### Removed (2026-11-15, three fields nothing read)
- `DetectionResult::class_confidences` (never filled, so Python's `class_confidences` was always empty),
  `VideoDetectionConfig::output_path` (nothing wrote that file) and `PipelineConfig::timeout_ms` (`pull_sample` takes its
  own timeout). The contract test and the Python stub follow.

### Changed (2026-11-15, a config mistake is an error, not a default)
- The TOML loader refuses a value of the wrong type and an integer its field cannot hold with `InvalidValue`, and logs
  the key and what it should have held (`config: input_width must be a whole number from 0 to 4294967295`); a key
  nobody reads stays ignored, as in the JSON loader (owner decision). `TomlConfig.WrongTypesFallBackToTheDefaults`,
  `OutOfRangeIntegersFallBackToTheDefaults` and `LabelArraysKeepOnlyTheirStrings` became `AWrongTypeIsInvalidValue`
  and `AnIntegerOutsideItsRangeIsInvalidValue`, and the fuzz property `TomlUnsignedFieldsTakeOnlyTheirRange` expects
  the error. The CLI exits 2 with `cannot load --config <path>: <reason>` when a named `--config` does not load; it
  streamed on defaults (ctest `Cli.ABrokenConfigFileFails`). Unknown source and encoder names still fall back.

### Changed (2026-11-15, every WebRTC stream setting reaches the pipeline)
- `webrtc_pipeline_description(const StreamConfig&)` is exported, and every `StreamConfig` field changes its text:
  `bitrate_kbps` is webrtcsink's `start-bitrate`, `turn_servers` its `turn-servers` array, `producer_id` its `meta`
  name. `peer_id`, which webrtcsink has no use for, is deleted from `StreamConfig`, the config loader's
  `StreamSettingsConfig` (`peerId`) and the Python binding. `VideoEncoder::H264_Hardware` and `H264_Software`, which
  gave the same pipeline because webrtcsink picks the encoder by rank, are one `H264`; the CLI and config name is
  `h264`, and `h264-hw` and `h264-sw` still read (owner decisions). The default STUN server is written `stun://`, the
  form webrtcsink parses. Test `WebRtcStreamConfig.EveryStreamSettingChangesThePipelineText` with a structured
  binding of StreamConfig's 14 fields; `ConfiguresATestPatternStream` parses a TURN array and a producer name.

### Fixed (2026-11-15, a callback that stops its own stream no longer hangs)
- `GStreamerPipeline::stop()` and `create_pipeline()` called from inside the buffer callback waited for that callback
  forever (it holds `callback_mutex`); they now refuse with one log line and `StateChangeFailed`. `request_stop()`,
  on `GStreamerPipeline` and `VideoDetectorPipeline`, is safe from any thread: the next sample returns
  `GST_FLOW_EOS`, the source ends the stream and `has_ended()` turns true; a new `start()` forgets it. The flags and
  the callback's thread are one `Impl` member. Each `set_*_callback` says where it runs, and
  `docs/source/inference_preprocessing.rst` says so too. Tests `StopFromInsideACallbackIsRefusedAndRequestStopEndsTheStream`
  for both classes and `ARestartAfterRequestStopStreamsAgain`; `ci-build-and-test.sh` passes ctest `--timeout 300`, so
  a hang ends after five minutes. clang-tidy counts per check unchanged or lower.

### Added (2026-11-15, the video pipeline counts what it does)
- `VideoDetectorPipeline::stats()` returns `VideoDetectionStats`: frames, errors, the last inference time, the first
  and last timestamps, and `dropped`, the frames a live source made between two that reached the detector (from
  their timestamps and the caps' rate). `camera_detection_pipeline_tail` and `video_detection_pipeline_tail` export
  what follows the source, so `YoloDetector.ASlowDetectorSeesTheNewestFrame` runs the camera's leaky tail behind
  `videotestsrc is-live=true`: five 200 ms detections at 30 fps drop frames, the lossless tail drops none of 12. The
  string test of the camera description stays. clang-tidy counts per check unchanged for the two files.

### Added (2026-11-15, a live video source drops stale frames on request)
- `VideoPace`: `video_detection_pipeline_description` and both `create_video_detection_pipeline` overloads take
  `VideoPace::Live`, which adds the camera pipeline's leaky one-frame queue and `max-buffers=1 drop=true` sink, so
  an RTSP camera behind a slow detector shows the newest frame. `Lossless`, the default, keeps reading a file at the
  detector's pace, as 6219631 chose.

### Changed (2026-11-15, the video pipeline keeps its model input)
- `preprocess_frame_into` fills a `PreprocessedFrame` the caller keeps: its buffer keeps its capacity, and a stretch,
  which writes every value, no longer fills it first. `YoloDetector::detect_frame` takes such a scratch input, and
  `VideoDetectorPipeline` keeps one for its streaming thread. On a Pi 5 a 1280x720 frame took 1.97-2.16 ms instead
  of 2.69-2.77 ms to preprocess (`BM_PreprocessFrameInto` against `BM_PreprocessFrame`, RelWithDebInfo, three runs).
  New test `AKeptBufferHoldsWhatAFreshOneDoes`; the pipeline's three callbacks sit in one struct.

### Fixed (2026-11-15, nlohmann's vector scan under GCC's UBSan)
- The Linux x64 GCC Debug lane failed `AContinuedGeneratorGivesTheTokensOfAFreshOne` (run 43707801504): UBSan
  reported `_mm_loadl_epi64` in nlohmann's `copy_plain_halves` as a misaligned load of `__m64_u`, an unaligned load
  by design that GCC 16's header type trips; the first assistant message of 8 to 15 bytes took that path. Under GCC
  with UBSan the nlohmann module is built with `JSON_NO_SIMD`.

### Changed (2026-11-15, a chat turn continues the last generator)
- A greedy `generate` without `json_schema` keeps its GenAI generator: the next prompt rewinds it to the start the
  two share (`OgaGenerator_RewindTo`) and appends only the rest (`OgaGenerator_AppendTokens`), so a chat turn no
  longer runs the whole conversation through the model. The kept generator has room for the prompt, the budget and
  1024 more tokens, capped at `genai_config.json`'s `context_length`; the decode loop now ends at
  `max_new_tokens` itself. Sampling, a schema, a prompt that shares nothing or one that does not fit start a fresh
  one. New test `AContinuedGeneratorGivesTheTokensOfAFreshOne`. On a Pi 5, turn 5 of the replayed chat reaches its
  first token after 48 ms instead of 605 ms. `perf_host_text.py`'s single reply samples with `top_k` 1, greedy on a
  fresh generator, so its time to first token stays a whole prefill (97 ms); `text_chat_python` drops the ratio,
  which a lost continuation would not move.

### Added (2026-11-15, a replayed chat timed)
- `perf_host_text.py --chat` replays a fixed five-turn chat through the Python binding and reports the first and the
  last turn's time to first token; `quality-report.toml` declares it as `text_chat_python`. On a Pi 5 turn 5 waited
  4.75 times as long as turn 1 (127 -> 605 ms), since every turn sends the whole conversation again (BACKLOG).

### Changed (2026-11-15, the ORT thread default is the family's rule)
- `SessionConfig` and `YoloConfig` default their intra- and inter-op threads to `shipped_ort_threads()`: usable CPUs
  (the affinity mask) but one, 1 to 8, as OrchestrANT does (owner decision; was a fixed 4 and 4). Measured on a Pi 5
  with four CPUs (p50 of two-cats, two runs each): 3 threads 227-229 ms, 4 threads 235-252 ms, ORT's own default
  237-250 ms, 7 threads 520-542 ms. A config's `intra_op_threads` and the demo's `--threads` still win; the Python
  binding exposes `shipped_ort_threads()`.
- The demo's `--threads 0` asks for ONNX Runtime's own default, and `quality-report.toml`'s `[perf]` times it beside
  the shipped count (`detector_cpu_ort_default`); new golden test `Golden.DemoThreadsZeroAsksForOrtsDefault`.

### Changed (2026-11-14, the demo's `main` is split; clang-tidy's size and complexity lists are empty)
- `inference_demo.cpp`: `parse_demo_options` reads the flags into `DemoOptions` (one `whole_at_least` for the three
  numbers, `take_switch` and `take_value` for the two kinds of flag), `base_config` lays the command line over the
  TOML, `run_detector_mode` holds the image and latency modes, and `run_examples` runs the asked-for examples through
  `failed_example`. The example prints its shapes through `print_declared_shape` and `joined` instead of three copies
  of the same loop. The file's clang-tidy warnings fall from 65 to 45; messages and exit codes are as before (the 9
  golden cases, `--help`, an unknown flag, a bad number, a dangling value and the default run, checked in the
  arm64 image). With this the size and complexity findings the thresholds named are all gone.

### Changed (2026-11-14, the CLI's `main` is split)
- `apply_log_level`, `build_stream_config` (the `--config` file, the source, the encoder and the command-line
  overrides), `run_webrtc` and `wait_for_stream` take the work out of `main`, which leaves clang-tidy's size list.
  Checked by hand in the arm64 image: a bad `--log_level` exits 2, no flag prints the version, and `--webrtc`
  against a server that is not there ends in "Stream failed" with exit 1.

### Changed (2026-11-14, two GStreamer callbacks leave the complexity list)
- `find_element_of_type` walks the bin with `gst_iterator_find_custom`, which restarts the walk itself on a resync,
  in place of a hand-written iterator loop. `on_bus_element` tests the event name with `std::string_view`'s
  `starts_with`/`ends_with`: GLib's `g_str_has_prefix` and `g_str_has_suffix` are macros that branch on every call
  and gave the eight-line callback a cognitive complexity of 44. The 63 pipeline and WebRTC cases pass in the arm64
  image.

### Changed (2026-11-14, `populate_config` reads its keys through two helpers)
- `populate_model` and `populate_pipeline` read each key through `take` (a value of another type gives the default,
  as `value_or` did) and `take_string` (text only), in an anonymous namespace. `populate_config` leaves clang-tidy's
  complexity list (62 before), and the file's clang-tidy warnings fall from 34 to 11. The 13 TOML cases pass in the
  arm64 image.

### Changed (2026-11-14, `parse_webrtc_config` reads its fields in one list)
- The 28 `if (auto result = ...; !result)` blocks became one `first_error({...})` per section: the first failure in
  field order is returned as before, and every field is read first, which only a valid file keeps. It leaves
  clang-tidy's size and complexity lists (cognitive complexity 44 before). The 59 config cases pass in the arm64
  image.

### Changed (2026-11-14, `OnnxInferenceEngine::initialize` is split)
- `initialize` keeps the check, the session and the name caches; `configure_session_options` sets profiling,
  threads, execution mode and the memory pattern, and `append_provider` puts the provider on the options, with the
  same error codes and `provider_error` texts as before (a failure with a way out is still logged). It leaves both
  clang-tidy lists (it was 316 lines in the hub's count and of cognitive complexity 29). Build and 263 ctest cases
  green in the arm64 image (22 skipped there, as before).

### Changed (2026-11-14, clang-tidy's size and complexity limits are written down)
- `.clang-tidy` sets `readability-function-size.LineThreshold` to 80 (the other repos' gates) and
  `readability-function-cognitive-complexity.Threshold` to 25 (clang-tidy 23's default), so the graded clang-tidy
  set no longer moves with the clang version. The first run adds five size findings: the two `main`s of the CLI
  and the demo, `parse_webrtc_config`, `run_onnx_inference_example` and `OnnxInferenceEngine::initialize`; they and
  the seven complexity findings are listed in `BACKLOG.md`.

### Changed (2026-11-14, a model's declared shape; owner decision of the day) — API change
- **`get_input_shape` and `get_output_shape` return a `DeclaredShape`**, whose dimensions are
  `std::optional<std::size_t>`: a dynamic one (ONNX Runtime's -1) is empty, in Python `None`. They returned a
  `TensorShape` whose cast turned -1 into 18446744073709551615. The owner chose the optional over 0 and over a signed
  type. `TensorShape` stays for tensors, whose dimensions are always known.
- **A non-tensor input or output is `InvalidInputType` or `InvalidOutputType`.** The getters read the shape through
  the C++ wrapper, which aborts under `ORT_NO_EXCEPTIONS` and read a sequence's null tensor info; they now use the C
  API, as `to_tensor_data` does. `YoloDetector`'s `fixed` reads an empty dimension as dynamic, and the demo prints it
  as `?`.
- Tests: `OnnxEngine.ADynamicDimensionIsReportedAsDynamic`, `OnnxEngine.TheShapeOfASequenceOutputIsInvalidOutputType`
  and a pytest for the bound getters; both test model builders write a negative dimension as a `dim_param`.

### Changed (2026-11-14, a frame is copied once, and every run borrows one MemoryInfo)
- `extract_buffer_info` assigns the mapped frame to its vector in one pass; `resize` zero-filled the 2.7 MB of a
  720p RGB frame that the following `memcpy` overwrote at once.
- `OnnxInferenceEngine::initialize` makes the CPU `Ort::MemoryInfo` once, and `run_inference` and
  `run_inference_multi_input` borrow it instead of creating one per call. No gain is measured: by instruction count
  our code is about 1 % of a detected frame. The scratch tensor stays in `BACKLOG.md`.

### Added (2026-11-14, the suite runs twice in one tree, and the demo's output safety runs at all)
- **`Golden.DemoKeepsExistingOutputs`** runs `scripts/linux/tests/test-demo-detector-safety.sh` with the built demo,
  the locked model and `two_cats.jpg`: the demo refuses a detector output, a repeat output or a profile that already
  exists, and a picture that is no JPEG. No workflow, script or CMake file named the suite before.
- **The clang Linux lane runs ctest a second time on the same build tree** (`docs/test_results_second_run.xml`), so
  a test that leaves a file behind fails in CI, not first on a developer's box, as the demo's image check did
  before c29f25a. Its report joins the clang leg's gated list (`ci_junit_reports`), so a skip there fails too.

### Removed (2026-11-14, `kGenaiHasGuidance`)
- Every lane's GenAI has llguidance since 2fb3ab7, so the test constant was `true` everywhere and its three
  `JsonSchemaUnsupported` branches were dead. They are gone; `TextGeneration.AJsonSchemaHoldsTheOutputOrIsUnsupported`
  is `AJsonSchemaHoldsTheOutput`. `Src/text_generation.cpp` still maps GenAI's "guidance unavailable" text to
  `JsonSchemaUnsupported` for a GenAI built without it.

### Added (2026-11-14, GenAI gets ORT's chain proof at configure time)
- `accelerantgine_find_chain_genai` in `cmake/OrtPackageVariant.cmake` finds GenAI's header as before and then runs
  `accelerantgine_assert_ort_chain_build` on the library `text_generation.cpp` loads: `lib/libonnxruntime-genai.so`
  must hold `/opt/onnxruntime-genai/`, `onnxruntime-genai.dll` in `bin\` or `lib\` must hold the Windows chain's
  `C:\temp\onnx-genai-src` path. The proof's messages name the library they judge. Nothing changes at run time.
- Tests: six GenAI cases in `test-ort-chain-proof.sh` (chain and foreign on both systems, a header without its
  library, no header); recipe `genai-chain.proof-dropped` in `lane-mutations.json`. The image's own GenAI passes.

### Added (2026-11-14, frame preprocessing and the pipeline quoting are fuzzed)
- **`PreprocessFuzz.NeverReadsOutsideTheBuffer`** feeds `preprocess_frame` any format, frame size, stride, plane
  offset, a declared size up to 8 bytes off the real one, target sizes up to 48 and both modes. The answer is an
  error, or exactly 3*w*h values within 0 to 1 that equal a slow nearest-floor reference value by value, so a later
  speed-up of the sampler cannot change a pixel. The reference also refuses any pixel past the declared size.
- **`PipelineQuoteFuzz.QuotedValuesRoundTrip`**: whatever `quote_pipeline_value` gets, the quoted text holds no
  unescaped quote and gst-launch's backslash rule gives the value back.
- Both run in the clang Debug lane's `fuzzTestSuite` (ASan, fatal UBSan). Recipes
  `cxx.preprocess-height-bound-removed` (a dropped bound check the property catches) and
  `cxx.pipeline-quote-unescaped` join the weekly C++ mutation run.

### Added (2026-11-13, mutation recipes against the detector code, run weekly; owner decision)
- **Eleven recipes mutate `Src/yolo_detector.cpp`** (`scripts/linux/tests/cxx-mutations.json`): the cut to the
  frame removed or moved before suppression, suppression put back on corner rows, the frame no longer required, the
  corner order, the class range and the score's finiteness unchecked, a strict threshold, red and blue swapped, the
  letterbox offset dropped and the mapping's sides swapped. All eleven fail their tests (proved on the arm64 dev
  host, clang Debug, in about three minutes on incremental rebuilds).
- **`cxx-mutations.yml` runs them weekly and on dispatch**, not on a push: it builds the clang Debug tree once and
  proves each recipe in place through `scripts/linux/cxx-mutation-test.sh <ctest regex>`, which exits 3 for a mutant
  that does not compile (the pinned hub runner still counts that as caught; see the 2026-11-28 entry). The lint
  gates' staleness check covers the new manifest.

### Changed (2026-11-13, a schema failure has the same kind as in Rust; owner decision)
- **A generator that refuses a schema is `GenerationFailed`.** With a schema set, `TextGenerator::generate` turned
  every generator error but "Guidance is unavailable" into `InvalidOptions`; OxidANT calls the same case
  `GenerationFailed`. C++ now does too. **A caller that matched `InvalidOptions` for it matches
  `GenerationFailed`** (status 8 in the C API, where it was 7).
- **A schema that is no JSON object is `InvalidOptions` before the engine sees it**, as in OxidANT; before, the
  engine's own complaint decided.

### Changed (2026-11-13, two owner decisions)
- **A late frame and the end of a stream have codes of their own.** `YoloDetector::detect_from_gstreamer` returned
  `InputAllocationFailed` for every failed pull. It now returns `OnnxError::FrameTimeout` when no frame came in
  time and `OnnxError::EndOfStream` when the stream has ended; a broken stream and a pipeline without a sink keep
  `InputAllocationFailed`. Both values are appended (15 and 16), so no existing number moves; Python has them as
  `OnnxError.FrameTimeout` and `OnnxError.EndOfStream`. **A caller that compared with `InputAllocationFailed` to
  notice the end of a file must compare with `EndOfStream`.**
- **`GStreamerPipeline::has_ended()` is true right after the pull that met the end.** `pull_sample` asks the sink
  itself; before, the answer came with the bus message, a moment later.
- **The factories that take only a model path read the layout from the model.**
  `create_camera_detection_pipeline(device, model_path, ...)` and `create_video_detection_pipeline(source,
  model_path, ...)` used the `YoloConfig` default, the YOLOv5 layout, and so refused every model that names another
  one, the shipped model too. They now take the layout the model names (`kataglyphis.output`); a model that names
  none is read as the default, as before.

### Changed (2026-11-13, an error is printed under its name)
- **`to_string` beside `OnnxError`, `GStreamerError`, `WebRTCError` and `ConfigError`.** Each is a `constexpr`
  `switch` without `default` in the enum's module interface, so a new value fails the build there. The demo printed
  nine errors as numbers (`Failed to initialize ONNX Runtime: 1`) and now prints `ModelLoadFailed`; the
  `Video detection failed` log line names its code too.
- **The Python bindings keep no name table of their own.** `kataglyphis_bindings.cpp` held one for `ConfigError` and
  one for `OnnxError`; both are gone, and the exception text is `to_string`'s (the same names, so no message
  changes).
- Tests: one commit test per enum walks its values and finds a name of its own for each, three demo tests expect
  the name, and two pytest cases read the name from the exception. Not done, kept in `BACKLOG.md`: a last-error
  text with the reason, and the codes that several causes share.

### Fixed (2026-11-13, two small backlog entries)
- **A model that names another preprocessing than the config fails at the start.** The DEIM model carries
  `kataglyphis.preprocess=stretch` beside `kataglyphis.output`, and `YoloDetector::initialize` read only the output
  key: a model that wants letterbox would have been stretched and given wrong boxes on every frame without an
  error. `initialize` now returns `InvalidInputShape` and logs both names when the model's key contradicts
  `YoloConfig::preprocess_mode`; a model without the key passes as before, and no default changes.
- **An old `uv` is told that it is too old.** `pyproject.toml` sets `required-version = ">=0.11.3"` under
  `[tool.uv]`, a lower bound and not the hub's pin, so a newer local uv keeps working. A uv below the bound stops
  with `Required uv version ... does not match the running version` (seen with 0.11.3 against a bound of 0.13.7).
  0.11.3 is the oldest release seen reading the revision-5 lock (`uv export --locked` on the Pi), not a proven first
  one. The "broken lock" the Pi once showed was a nested docs submodule off its pinned commit, not the age of uv.

### Changed (2026-11-13, the hub's hook pair)
- **A push runs the lint gates and the script suites.** The hub pin moves from da9b23a to ed3d170, which holds the
  consumer hook pair: `git config core.hooksPath third_party/ANTfrastructure/shared/linux/templates/git-hooks` once
  per clone. A commit then checks what is staged in seconds; a push runs `scripts/linux/run-lint-gates.sh` and the
  new `scripts/linux/pre-push-checks.sh`, every script suite that needs no build. The wrapper loses its own
  stale-recipe loop, which the hub's gates do now. Owner, 2026-11-13: the hub pair is this repo's hook, and
  `.pre-commit-config.yaml` stays as the configuration for a run by hand, because the pre-commit framework cannot
  install beside `core.hooksPath`.

### Changed (2026-11-13, the decoder cuts to the frame and replays ModelANT's decode cases)
- **`decode_detections` returns boxes cut to the frame, for every layout (lead, after the owner's rule of 2026-11-12).**
  The cut sat in the private `YoloDetector::post_process`, so the public decoder returned uncut boxes and could not
  meet two of ModelANT's nine decode cases (`box_cut_at_each_frame_edge`, `letterbox_box_in_padding_cut`). It is now
  the decoder's last step, with the same arithmetic; the two raw layouts are still suppressed first and cut after.
  `post_process` adds nothing to the boxes. Rust, Python and C++ each have one function from raw rows to cut boxes.
- **`FrameMapping` carries the frame's size: `frame_width` and `frame_height` follow its four floats.**
  `preprocess_frame` and `detect` fill them, and the detector reads the frame from the mapping alone. A mapping whose
  size is zero is `InvalidInputShape` from `decode_detections`, so a caller cannot leave the frame out and get uncut
  boxes: an old four-float initialiser still compiles, leaves the size at zero and is refused at the first call. The
  function's signature is unchanged.
- **The commit suite replays every decode case of `contracts/inference-v1.json`**
  (`YoloDecoder.MatchesTheDecodeCasesOfTheSharedModelAntContract`): the case's rows, threshold, mapping and frame
  through `decode_detections` with `CornersScoreClass`, the list compared in row order within the contract's
  tolerances. It asserts the contract's layout, order and class count, and names no case, so one ModelANT appends is
  replayed without an edit. The fuzz properties now also require every box to lie on the frame.
- **The ModelANT pin moves from 78d10cf to a6eaca1**, the commit that adds the `decode` section. No fixture and no
  preprocessing case changed; `models/models.lock` already names `deim_dfine_n_coco-v2`.
- **An embedded text file is a char array, no longer one raw string literal.** MSVC refuses a string literal over 16380
  bytes (65535 once adjacent literals are joined) and the contract is 12.5 KB, growing with every case.
  `kataglyphis_embed_text_file` writes one char per byte with a terminator, so the variable is the same
  `std::string_view` and no size limit applies; a CRLF checkout embeds LF. A path was not chosen: the staged Windows
  suites run on another machine than the one that built them. `test-embed-text-file.sh` reads the include back.
- **Proven with source mutants, by hand.** `mutations.yml` builds no C++, so `lane-mutations.json` gains recipes for
  the embed alone (`embed.*`, four, each caught by `test-embed-text-file.sh`). Built in the image (clang Debug,
  arm64): the cut removed fails the replay on `box_cut_at_each_frame_edge` and `letterbox_box_in_padding_cut`;
  suppression on corner rows fails it on `overlapping_boxes_all_stay` and on the two cases whose row order it breaks;
  the corner-order check dropped fails it on `corners_finite_and_ordered`; the cut moved before suppression and the
  frame no longer required each fail their own test. Not built here: MSVC and clang-cl.
- **For OmniAccelerANT:** the C ABI does not move. `packages/kataglyphis_native_inference` calls `kataglyphis_add`
  alone and builds no `FrameMapping`. A C++ caller of `decode_detections` must now name the frame in its mapping.

### Changed (2026-11-12, MIGraphX is AMD's plugin module)
- **`ExecutionProvider::MigraphX` goes through AMD's plugin execution provider (owner, 2026-11-12); it has not run with
  AMD's module yet (last but one point).** Hub ffdbcf1c took `libonnxruntime_providers_migraphx.so` out of
  `:latest-rocm`; since then every `migraphx` request here ended in `ProviderUnavailable`. The engine now looks for
  `libmigraphx-ep.so` in `$ORT_AMDGPU_EP_ROOT/lib` when that variable is not empty, then beside the loaded
  `libonnxruntime.so.1`; registers it once per process as `MIGraphX`; and appends one of its devices with the option
  `device_id`. The by-name append, `migraphx_mem_limit` and the lookup in `GetAvailableProviders` are gone, with
  `test-migraphx-limit-portability.sh`. `Src/ort_plugin.hpp` holds one row per plugin provider; CUDA keeps its present
  loading (`BACKLOG.md`).
- **The provider's name is `MIGraphX`.** AMD's module takes the registration name as its own, so a session and an ONNX
  Runtime profile say `MIGraphX`, no longer `MIGraphXExecutionProvider` (read in AMD's source, not seen on a card). The
  device name stays `migraphx`. The hub pin moves from d66d390 to da9b23a, whose `verify_ort_profile.py` expects
  the new name; no profile from a card has been checked with it.
- **A `migraphx` request that cannot load still fails; it does not become a CPU session.** A missing module, a failed
  registration and a device the plugin does not offer are each `ProviderUnavailable`, and `provider_error()` names the
  paths looked at and ONNX Runtime's reason. `provider_available(MigraphX)` now says whether the module is on disk; it
  cannot say that a card answers. An invalid device index is `ProviderUnavailable` too, where it was
  `SessionCreationFailed` with the in-tree provider. On Windows the request stays `ProviderUnavailable`.
- **A registration lasts for the process.** ONNX Runtime drops a plugin with the process's last environment, and each
  engine owns its own, so the engine keeps one environment reference for good after the first successful registration.
  One lock covers registering, listing the devices and appending one. A name that another library of the process
  registered first is used and not registered again, since ONNX Runtime refuses a name a second time.
- **AMD packages carry the CPU ONNX Runtime, the plugin module and its license tree.** `-DKATAGLYPHIS_ORT_VARIANT=amd`
  takes `/usr/local/lib/onnxruntime-cpu` (the rocm image has no GPU prefix any more), stages the module through the
  hub's `stage_ort_runtime`, protects it in the ELF closure and from CPack's AppImage patching, and fails the install
  when the staged file is not the image's. `packaging/third-party/components.json` lists it; its texts are the image's
  whole `licenses/` tree and `provenance.txt`, a new `tree` text of `third_party_notices.py`.
- **The candidate checks know the new layout.** `ci-gpu-candidate.sh` requires the image's module for `amd` and keeps
  the wheel proof for `nvidia`. `verify-gpu-packages.sh` requires the core and the module in an AMD package, compares
  the module and its texts with the image's in the tarball, DEB and AppImage, and proves every `libonnxruntime*` file
  against the image's CPU build, so an in-tree provider file fails it. `check-clean-host-inference.sh` requires
  `--device migraphx` to fail on the packaged module on a clean host. The package checks unset `ORT_AMDGPU_EP_ROOT`.
- **Not proven:** nothing here ran with AMD's module, on a card or in the x64 rocm image. The commit suite proves the
  search, the guard, the options and the error paths against the real ONNX Runtime with a stand-in module
  (`Test/common/plugin_ep_stub.cpp`). The card run and what may stop it are in `BACKLOG.md`.
- **For OmniAccelerANT:** the C ABI does not move. Its bundle must put `libmigraphx-ep.so` beside the
  `libonnxruntime.so.1` it loads, and whatever reads a provider name there must accept `MIGraphX`.

### Changed (2026-11-12, boxes are cut to the frame)
- **`YoloDetector` cuts every box to the picture (owner, 2026-11-12).** OxidANT's detector always did; here a box could
  reach a few pixels past the edge, as the bed's box did on ModelANT's two cats (x2 480.15 in a 480-wide frame). The
  cut runs in double and treats a sum that is no number as the near edge, so huge finite rows cannot turn into NaN: the
  decoder fuzz test holds. `Test/golden/two_cats_cpu.json` is re-recorded with the demo, and the threshold test's boxes
  moved inside its 7x2 input, where the cut leaves them as decoded.

### Fixed (2026-11-12, the Windows bundle step at the new hub pin)
- **`Build-Windows.ps1` takes the last object `New-PortableBundle` returns.** Since the hub at d66d390 that function
  checks each package's MSVC notice with a Python verifier, and the verifier's output lands in the pipeline before the
  result: `$portable` became a list, and `$portable.Bundle` ended both Windows lanes with "The property 'Bundle' cannot be
  found on this object" right after the pin moved. The fault is the hub's and is recorded for it; this repo is the only
  caller.

### Changed (2026-11-12, hub pin)
- **The hub moves from 54857fe to d66d390 (232 commits).** CI already builds in the image and with the actions of the hub's
  `develop`; the pin only decided which copy of the hub's scripts and gates this checkout runs, and it had fallen behind
  the image (owner, 2026-11-12: move all pins). No shared file this repo takes from the hub changed, and the
  consumer-pin, shared-config and ratchet gates pass at the new pin.

### Changed (2026-11-12, one box per object, and a model that does not fit is refused at the start)
- **Corner rows are no longer suppressed (owner, 2026-11-12).** `xyxy_score_class` is the output of an end-to-end model,
  one row per object; the overlap suppression that the raw YOLO layouts need merged two same-class objects that lie
  together. On ModelANT's two cats the detector now reports five rows where it reported four, as OxidANT and OrchestrANT
  count them; `Test/golden/two_cats_cpu.json` is re-recorded with the demo. The raw layouts keep `nms_threshold`.
- **`YoloDetector::initialize` compares the model with the config.** A model without an `images` input or with another
  fixed input size is `InvalidInputShape`; a config whose layout is not the one the model names, or corner rows without
  six values, is `InvalidOutputShape`; each with a log line that says what differs. Before, the wrong size failed every
  frame, and a DEIM model under the default YOLO layout decoded corners as centres into boxes that looked real: a
  `--config` without `output_layout` did exactly that. Set `output_layout = "auto"` for a model that names its layout.

### Fixed (2026-11-12, a failed image run leaves nothing behind, and the local gates see stale mutation recipes)
- **`--detector-image` decodes the image before it creates any output.** A missing or unreadable image left an empty
  output file and profile directory, and both must be new, so the corrected run was refused too. It is also why a second
  `ctest` in one build directory failed `Demo.ImageDetectionReportsAMissingImage`.
- **`scripts/linux/run-lint-gates.sh` checks the mutation recipes first.** A refactor that moves a line a recipe names made
  the recipe stale, and only CI's mutation gate said so after the push. The hub's `verify_mutations.py --stale-check` takes
  a tenth of a second and runs before the gates now.
- The test that aborts a child on purpose leaves no core file, and `core.<pid>` and `vgcore.*` files are ignored.

### Changed (2026-11-12, JSON schemas on Windows)
- **The schema tests expect an answer on Windows too.** The Windows chain builds GenAI with llguidance now (hub LAI-H2),
  so the three tests that asserted `JsonSchemaUnsupported` there failed on the first Windows lane run with the new image:
  the generator answered `{"a":"#$%"}`. `kGenaiHasGuidance` is true on every lane, the CLI test has one expected output,
  and the Python test lost its `win32` branch. A build without llguidance still refuses a schema; nothing in `Src/` changed.

### Fixed (2026-11-12, a model directory outside ASCII on Windows)
- **`TextGenerator::initialize` passes the model directory as UTF-8.** GenAI reads it so; it was passed in the ANSI code
  page on Windows, where a model below a user folder such as `C:\Users\Jörg` could not be loaded.

### Fixed (2026-11-12, a stream that ends or breaks is visible)
- **`GStreamerPipeline` reads its bus.** Nothing did, so a camera that was unplugged, a device that was busy and a
  video that reached its end all looked the same from outside: `pull_sample` returned `BufferAllocationFailed`, as it
  does for a frame that is merely late, and `VideoDetectorPipeline`, whose callbacks fire only for frames, looked alive
  for ever. `pull_sample` returns `StreamError` once an element reported an error, `has_ended()` is true after an
  error or the end of the stream, and `stream_error()` gives the failing element and its message, also for a `start()`
  that failed. `VideoDetectorPipeline` passes both on. The bus messages are dropped once read; they stayed queued for
  the pipeline's whole life.

### Fixed (2026-11-12, text that is not UTF-8, and a query during a generation)
- **A message that is not UTF-8 is `InvalidOptions`; it ended the process.** The chat messages go through the JSON writer,
  which has no error to return in a build without exceptions and called `abort()` on a broken sequence. The C API and the
  CLI reach it with any bytes: `--prompt "$(cat latin1.txt)"` died with SIGABRT. A NUL is refused the same way, since GenAI
  reads the templated prompt as a C string and dropped what followed; stop strings are checked too.
- **`TextGenerator::is_initialized()` no longer waits for a running generation.** It took the lock `generate` holds, so a
  Python thread asking during a streaming generation held the GIL the callback needed, and both waited for ever; asked
  from the callback itself it never returned.

### Changed (2026-11-11, the detector's per-frame cost and the camera's backlog)
- **The camera detection pipeline keeps one frame between capture and the detector.** The detector runs on the streaming
  thread, so one slower than the camera read the driver's oldest queued frame. A leaky one-buffer queue after the source and
  `appsink max-buffers=1 drop=true` hand it the newest. File and URI sources stay lossless.
- **`detect_frame` no longer copies its input.** `OnnxInferenceEngine::run_inference_in_place` runs on the caller's own
  buffer; `run_inference` keeps its copy for read-only callers and refuses a wrong size before making it. That saves a
  4.9 MB copy per 640x640 frame.
- **`preprocess_frame` divides each column offset out once per frame and normalises through a 256-entry table.** The floats
  are the same; the ModelANT contract cases pass unchanged.

### Fixed (2026-11-11, a second WebRTC start and cargo leftovers)
- **`WebRTCStreamer::start()` called again, or after a start that failed, returns `StateChangeFailed`.** It assigned a new
  loop thread over the running one, which ends the process.
- **A `cargo` run inside `Src/rusty_code` no longer breaks the library's link.** The source glob took cc-rs's probe sources
  under `rusty_code/target/`, each with a `main()` of its own.

### Changed (2026-11-04, a too-small runner)
- **A job the hub's `prepare-linux-ci-host` refused for runner disk re-runs alone** (`retry-disk-refusal.yml`, hub CON216). Any other
  failure stays failed. `On request`, `release.yml` and GPU candidate lanes are not named, so they never re-run.

### Fixed (2026-11-04, the CLI's stream status)
- **`--webrtc` exits 1 when the stream fails.** A codec or signalling failure printed its error and exited 0, so a caller
  could only read the log. A stop signal and a finite source's end stay 0, and `timeout` still reports 124 for an intended
  window. `Cli.StreamStatusTellsAFailureFromAStop` runs both cases on the real binary.

### Fixed (2026-11-03, an empty codec list on a fresh registry)
- **Packages with plugins ship `gst-plugin-scanner`.** With the fork off, a fresh registry scanned in process could
  register webrtcsink before its encoders, and a stream died with `No codec available` on a filesystem listing that plugin
  first. The Linux tarball, DEB and AppImage run the image's scanner through a `bundle-loader.sh` launcher; the Windows GPU
  ZIP, MSI and MSIX carry it beside the DLLs. `Src/bundled_gstreamer.cpp` names it in `GST_PLUGIN_SCANNER` and keeps
  `GST_REGISTRY_FORK=no` only where none travels. `--gst_check` now fails when GStreamer gives up on the scanner, and
  `check-package-fresh-registry.sh` streams each finished Linux package in that worst order, on both loaders.

### Fixed (2026-11-03, a card without a CUDA kernel)
- **A card the NVIDIA packages have no kernel for gets a message.** `initialize` runs a one-`Relu` model on CUDA
  before the real session. On `cudaErrorNoKernelImageForDevice` it returns `ProviderUnavailable` and logs the card and
  its compute capability, where the session used to start and its first node stopped. Every other probe failure stays
  for the real session to report. Seen on an RTX 2080 (compute capability 7.5) with the images' `86;87;89;120`.

### 2026-11-03: shellcheck reads the hub libraries the wrappers configure

- **Changed:** the CI wrappers name each hub library they set knobs for in a `# shellcheck source=` directive, so a knob the
  library stops reading now fails the warning ratchet. `shellcheck-warnings.allow` goes from 22 findings to 2; the two left
  are read by name inside the library, where the directive cannot show them.

### 2026-11-03: stop() ends when a pull races the callback

- **Fixed:** with a buffer callback set, a `pull_sample` that took the frame left the callback blocked in the
  streaming thread, so `stop()` never returned. The callback no longer waits. `AccelerANTgine_demo --gstreamer-only`
  hung on exactly this; it now pulls alone, fails on a missing sample and is the ctest `Demo.GStreamerExampleEnds`.

### Fixed (2026-11-03, MIGraphX hang)
- **MIGraphX no longer waits without end on an AMD GPU that does not answer.** `Src/hip_probe.hpp` copies four bytes to
  the selected GPU in a child process first. After 30 seconds `initialize` returns `ProviderUnavailable` and logs the
  reason, since the demos print only the error code. Seen under WSL on the RX 9070 XT, hub CON202.

### 2026-11-03 (Windows GPU checks call the hub's helpers)
- `Test-WindowsGpuHub.ps1` lists missing hub files with `Get-MissingBuildChildPaths`, and `Test-WindowsGpuCleanHost.ps1`
  isolates its environment with `Invoke-WithProcessEnvironment`; the private snapshot pair is gone from
  `WindowsGpuCandidate.Common`, so the clean-host check now needs the hub submodule.
- `WindowsGpuHub.Tests.ps1` holds the file refusal; `WindowsGpuCleanHost.Tests.ps1` gains a case that runs on any host.

### Changed (2026-11-03, detector model)
- **The detector model is `deim_dfine_n_coco-v2`.** v1 finds nothing on DirectML, where MatMul of a matrix by a
  1-D vector computes wrongly (hub CON220).

### 2026-11-03 (shared package and detector fixture checks)
- `verify-gpu-packages.sh` checks the demo and its binary through one helper, with the same messages and exit codes.
- `detector_fixture_demo` owns the second-profile fault for both detector suites, under the name
  `BAD_GPU_SECOND_PROFILE`. Duplicated blocks fall from 12 to 10.

### 2026-11-02 (hub ORT package checks)
- **`verify-gpu-packages.sh` calls the hub's `ort-package-proof.sh`** instead of carrying its ORT library and
  notice checks. Exit statuses are unchanged; diagnostics use the hub's wording.

### 2026-11-02 (perf-host)
- **`quality-report.sh --perf-host` latencies** in `quality-report.toml`, with `scripts/linux/perf-host.sh`, `perf_host_text.py`, the demo's `--detector-latency-runs N` and a tracked `perf/baseline-<cpu>.json`.

### Changed (2026-11-02, one owner per block)
- `scripts/linux/lib/detector-evidence.sh` owns the detector checks' input proofs, legs, profile checks and
  comparisons; `check-gpu-detector-parity.sh`, `diagnose-migraphx-detector.sh` and `profile-gpu-candidate.sh` keep
  their own usage, comparisons and verdicts. Their suites share `scripts/linux/tests/detector-fixture.sh`, and the
  Bash suites share `suite-fixture.sh` (root, scratch directory, failure accounting, refused commands;
  `test-suite-fixture.sh` proves it can fail).
- `scripts/windows/modules/WindowsGpuCandidate.Common.psm1` owns the Windows GPU checks' ORT file list, scratch directory,
  environment snapshot and path checks. `tests/WindowsGpuCandidate.Tests.ps1` tests it directly.
- `Invoke-ContainerBuild.ps1` and `Invoke-ContainerPythonBindings.ps1` forward their arguments to the new
  `Invoke-ContainerLane.ps1`; the suite runs each through `pwsh -File` against a stub runner. `Build-Windows.ps1` shares
  Debug and Profile's configure step and the GStreamer plugin lookup, and `BuildAstFixture.psm1` gains the wiring
  suites' AST helpers. Duplicated blocks fall from 53 to 10.
- Left in place: `verify-gpu-packages.sh`'s ORT library and notice functions (owned by the hub-side ORT work), and short
  parameter blocks and wiring assertions that repeat only a parameter or call shape. `ci-profile-bench.sh`'s
  stop-server function resembles the hub's `t_stop_children`, which lives in its test harness: production code does
  not source that.

### Changed (2026-11-02, AGENTS.md matches the tree)
- **The lint gates hold it there.** `run-lint-gates.sh` and `lint-gates.yml` run the hub's
  `verify_agents_drift.py`.
- **`AGENTS.md` names what the tree holds.** Section 5 names every workflow and both programs and
  `--perf-host`; the `Src/` and `Test/` rows list the modules and directories that were missing; the
  wheels are `cp3XY`/`cp3XYt` for the hub's `PYTHON_VERSION`, no longer `cp314`. The generated
  test-result page joins the docs toctree. `BACKLOG.md` lists LAI-A4, the demo's hanging
  `--gstreamer-only` and the fresh-registry webrtcsink risk.

### 2026-11-02: one owner per fact

- **Changed:** `resources/coco-classes.txt` is the hub's synced COCO list (`coco-classes` row);
  `yolo_detector.cpp` compiles it in and `inference_config.toml` no longer repeats the names.
- **Changed:** `AccelerANTgine_demo` reads its model path and output layout from config (the
  shipped TOML compiled in, or `--config`); `[model] output_layout` is new and an unknown name fails.
  `yolo_config_from` returns `std::expected<YoloConfig, ConfigError>`.
- **Changed:** one `ExecutionProvider` (`kataglyphis.execution_provider`) and one `ConfigError`
  (`kataglyphis.config_error`). `TomlConfigError` is gone. The text generator answers
  `ProviderUnavailable` for `MigraphX`, `Xnnpack` and `Dnnl`. Python: `OnnxExecutionProvider` and
  the upper-case `ExecutionProvider.CPU`, `CUDA`, `DIRECTML` become `ExecutionProvider.Cpu`, `Cuda`,
  `DirectML`. The C ABI's provider codes do not change.
- **Removed:** `GStreamerPipeline::seek`, `get_position_ns`, `get_duration_ns`, `get_caps_string`,
  `push_buffer`, `get_current_state`, `is_paused` and `resume`, no callers outside tests (start a paused
  pipeline with `start`); the never-read `display_results`, `save_to_file`, `enable_tensor_meta` and
  `synchronous_mode`; the unreachable no-ONNX Runtime CMake branch, the `Main.cpp` source group and
  `kataglyphis_collect_project_sources`.
- **Fixed:** every pipeline builder quotes its paths through `gstreamer::quote_pipeline_value`, so a
  path holding `" ! "` cannot split a pipeline.

### Changed (2026-11-01, tests that can fail)
- clang-tidy reports without `-fix` in `run-static-analysis-format.sh` and `Build-Windows.ps1`; its
  Linux findings go to `logs/code-quality/clang-tidy.txt`, and the script ends with
  `git diff --exit-code -- Src Test`.
- scan-build analyses a fresh, uncached `build-scan-build/` through `scan-build-cxx.sh`, with
  `--status-bugs`, and fails on 0 analysed units or a unit it could not analyse (it analysed 0 before).
- `ci-coverage.sh` fails below 83 % lines / 68 % branches (clang) and 69 % / 50 % (GCC);
  `Test/commit` gains `Demo.*` command-line tests that lift GCC's count back over its floor.
- The skip gate (`check-junit-skips.py`) reads every JUnit report of a leg, TSan and pytest
  included; `test_import_keeps_the_interpreters_gil_mode` replaces a skip on the GIL wheel with an
  assertion.
- The chain-only ORT proof moves into `accelerantgine_assert_ort_chain_build` in
  `cmake/OrtPackageVariant.cmake`, unchanged in behaviour.
- Each Linux leg uploads `test-reports-<arch>-<compiler>`; `quality-report.toml` reads its JUnit,
  coverage and clang-tidy rows from that artifact. The coverage summaries live in `logs/coverage/`,
  because `ci-profile-bench.sh` wipes `build/` before the upload, and the skip gate also reads the
  two text-contract pytest reports.
- New `mutations.yml` runs the hub's mutation gates over `scripts/linux/tests/lane-mutations.json`.

### Fixed (2026-11-01, bench-history)
- The Linux bench-history keys warn instead of gating wall time: run 41271221703 doubled
  `BM_DetectFrame` (+149 %) on a slower hosted CPU at an unchanged instruction count
  (1199545389 against 1199544916). The cachegrind instruction-count check stays the gate.

### Added (2026-11-01, CV features)
- YOLOv8/YOLO11 output: `YoloOutputLayout::CenterScoresByAnchor` decodes `[1, 4 + C, N]`, and
  `YoloOutputLayout::Auto` takes the layout from the model's `kataglyphis.output` metadata
  (`xyxy_score_class`, `cxcywh_objectness_scores`, `cxcywh_scores_by_anchor`); `Auto` without a
  known value fails `initialize` with `InvalidOutputShape`. `decode_detections` is exported, and a
  shape the layout cannot read is `InvalidOutputShape`, a property `fuzzTestSuite` checks on
  arbitrary shapes. `YoloConfig::labels` names the boxes (`yolo_config_from` fills it from the
  TOML `[model]` table).
- `ExecutionProvider::Xnnpack` and `ExecutionProvider::Dnnl`, and the error
  `OnnxError::ProviderUnavailable` (value 14) with `OnnxInferenceEngine::provider_error()`: a
  provider the runtime was not built with, or cannot load, is refused instead of running on CPU.
  `provider_available()` asks the runtime. In `:latest` XNNPACK runs on amd64 and arm64; DNNL is
  `ProviderUnavailable` on both, because the image ships no `libdnnl.so.3` (BACKLOG, hub CON191).
- The ORT intra-op thread count from the TOML `intra_op_threads` key and the demo's `--threads`;
  `applied_intra_op_num_threads()` reports what the session options received. The demo also
  takes `--config <toml>` and `--device xnnpack|dnnl`.
- `Test/golden` and its `golden` ctest label, run by the Linux lanes with the model required: the
  two-cats golden against a recorded demo run, a black frame with 0 boxes, XNNPACK and DNNL parity
  with CPU within 1e-4, XNNPACK's profile through the hub's `verify_ort_profile.py`
  (`check-gpu-detector-parity.sh` now takes `xnnpack` and `dnnl`, whose CPU leg keeps the
  caller's `LD_LIBRARY_PATH`), and the thread knobs.

### Changed (2026-11-01, CV features)
- A CUDA, MIGraphX or DirectML request on a runtime without that provider now fails with
  `ProviderUnavailable` instead of `SessionCreationFailed`. The Python enums gain the new values.
  The C ABI is unchanged by these.

### Changed (2026-11-01, text options: seed, JSON schema, stop)
- **C ABI change.** `kataglyphis_text_options` gains `struct_size` as its first field, so an
  embedder built against the previous header must be rebuilt; OmniAccelerANT's
  `packages/kataglyphis_native_inference` sees it once its `third_party/AccelerANTgine` pin moves.
  Appended after `top_k`: `seed`, `json_schema`, `stop`/`stop_count` and
  `token_ids`/`token_id_capacity`. `kataglyphis_text_options_default` sets `struct_size` and every
  default; `_generate` reads an appended field only when `struct_size` covers it
  (`KATAGLYPHIS_TEXT_OPTIONS_V1_SIZE` is the smallest accepted). New status
  `KATAGLYPHIS_TEXT_JSON_SCHEMA_UNSUPPORTED` (10) and macro `KATAGLYPHIS_TEXT_NO_SEED`.
- `GenerationOptions` gains `seed`, `json_schema` (GenAI's llguidance) and `stop`; `TextGenError`
  gains `JsonSchemaUnsupported`, returned where GenAI lacks llguidance (the Windows chain). The
  nanobind `GenerationOptions` and the CLI (`--temperature`, `--seed`, `--json_schema`, `--stop`)
  carry them.
- Tests on the tiny model: repeated seed, four seeds, schema output, stop strings, an old-size
  options struct, and `sizeof`/`offsetof` asserts for every public struct in C++ and C17.
- `resources/models/llm.lock` pins OrchestrANT's SmolLM2-135M row; Linux CI fetches it and the
  commit suite and Python lane replay ModelANT's `text-generation-v1` `capital-of-france` ids.
- BACKLOG records the llguidance probe: the hub tiny model's tokenizer is accepted.

### Changed (2026-11-01, python-static strict)
- `python-static.yml` runs the hub's Ruff and ty lane with `strict: true` on push; ty reports 0
  diagnostics, down from 6.
- `Bindings/python/kataglyphis_inference/_core.pyi` is tracked, and `ci-python-bindings.sh` fails
  when a built wheel's stub differs (`scripts/linux/check-python-stub.py`, tested by
  `scripts/linux/tests/test-check-python-stub.py` in the lint gates; `test-ci-python-lock.sh` proves
  a drifted stub stops the lane before install). `stubgen-patterns.txt` adds
  the `__version__` stubgen skips.
- The ANTfrastructure pin moves to hub 4c592f36, past the commits that let ty resolve `pytest` and
  the docs theme in `python-static.sh` and in the quality-report measurement.

### Added (2026-11-01)
- **Four benchmarks and a history.** `perfTestSuite` adds `BM_PreprocessFrame`, `BM_DetectFrame`,
  `BM_SessionCreate` (the locked DEIM model, one ORT thread) and `BM_TextGenerateTiny` (the hub's
  tiny GenAI model). Every Linux leg uploads `results.json` and compares it through the hub's
  `bench-history` action (keys `perf-<arch>-<compiler>`); a doubled gated time fails. The Windows
  lanes upload theirs too and report them ungated (`perf-win-x64`, `perf-win-arm64`); the staged
  suites carry the DEIM model beside them. `quality-report.toml` declares the two develop keys,
  `bench-history-perf-x64-gcc` and `bench-history-perf-x64-clang`, for fleet-health.
- **An instruction-count check.** `scripts/linux/perf-cachegrind.py` counts `BM_PreprocessFrame` and
  `BM_DetectFrame` under cachegrind and records them per leg; a key with a baseline in
  `perf/cachegrind-baseline.json` fails over max(3 %, 3 x the recorded spread). `x64-clang` and
  `x64-gcc` are armed from runs 41262095971, 41262109303, 41262111394, 41262113304, 41262115286 and
  41262117193 (five CPU models, spread under 1e-5).
- `YoloConfig` gains `intra_op_num_threads` and `inter_op_num_threads` (default 4, as before).

### Changed (2026-11-01)
- **PowerShell complexity is strict on push and PR.** `Build-Windows.ps1` runs each build step from a
  named function and the GPU package fixture shares its archive, cabinet and MSI helpers, so `scripts/`
  has no unit over the hub's limits; `powershell-quality.yml` now fails on a new one. Build behaviour
  and the fixture's checks are unchanged.

### Fixed (2026-11-01)
- **Ruff findings 13 -> 0, ty diagnostics 16 -> 6** in the hub's `python-static.sh`: shebang
  scripts got their executable mode, the package `__init__` re-exports `__doc__` and `__version__`
  explicitly instead of carrying unused `noqa` codes, the producer proof types its file digests
  with a `TypedDict`, the artifact test narrows regex matches before use, and the free-threading
  test checks the interpreter version before `sys._is_gil_enabled()`. The six left are imports the
  static lane cannot resolve: `pytest`, the compiled `._core` and the docs theme.

### Added (2026-10-31)
- **`scripts/linux/quality-report.sh`** runs the hub's `quality-report.sh` on this checkout; the
  tracked `quality-report.toml` declares the docs build list, lane outputs and repo metrics it reads.
  The code-quality-report workflow sets `quality-report: true`, so every push and PR is graded against
  the newest successful develop record and uploads `code-quality-measurements`.
- **Security audit lane and enforced `sha-pin`.** `security-audit.yml` calls the hub's lockfile audit on push, PR, Mondays and dispatch; the lint gates arm the hub's `sha-pin` workflow convention.

### Security (2026-10-31)

- The Linux release presets turn on `myproject_ENABLE_HARDENING`: fortify, stack protector,
  stack-clash and CET compile flags on the project and its static dependencies, PIE executables and
  `-z relro -z now`. `ci-release.sh` fails unless the `.deb` and `.tar.gz` show them in the CLI,
  the demo and `libAccelerANTgine.so` (`verify-package-hardening.sh`). v0.0.3's packages lack
  BIND_NOW, the stack protector and fortify everywhere.
- googletest's archive is checked against its SHA256 (`URL_HASH`); a wrong hash fails configure.
- The GPU candidate workflows check out without persisting the job token (`persist-credentials: false`).

### Added

- Profile the extracted Linux DEB on the selected GPU alongside the candidate tarball and AppImage.
- Linux and Windows GPU candidate workflows can be called by other workflows, with optional GPU profiling.
- Windows GPU package builds stage selected image GStreamer plugins and their DLL closure for portable,
  installer and MSIX layouts. The package notice gate still requires verified dependency license
  provenance; the currently cached image also lacks the VP8 encoder.

- Inference and YOLO configurations expose CUDA, MIGraphX and DirectML provider selection and
  a device ID. GPU providers require a matching ONNX Runtime and its dependencies.
- Linux CPack can opt into NVIDIA or AMD provider staging with distinct artifact names and
  host runtime search paths once the shared ANTfrastructure packaging APIs are adopted.
- A manual Linux GPU candidate workflow covers NVIDIA x64 and arm64 and AMD x64. Its artifacts
  are unverified until the shared tooling is adopted and GPU inference is checked on hardware.
- Windows local builds accept an optional ``-ParallelJobs`` limit; the default is unchanged.
- `kataglyphis.text_generation`: language models on the chain's ONNX Runtime GenAI, loaded at run
  time, so the library does not link GenAI and the packages are unchanged. `TextGenerator` applies
  the model's chat template, streams decoded text, stops at the end token or the budget, cancels
  from any thread and reports the time to the first token and the decode rate
  (`docs/source/text_generation.rst`). The C API adds `kataglyphis_text_generator_create`,
  `_generate`, `_cancel`, `_destroy`, `kataglyphis_text_options_default` and
  `kataglyphis_text_status_message`; nothing existing moves, so OmniAccelerANT's plugin keeps
  building. Python gets `TextGenerator`, the CLI `--chat_model`, `--prompt` and `--max_new_tokens`.
  The tests generate the hub's tiny GenAI model at configure time.

- Every package lists its third-party components with version, SPDX license, source and license
  texts in `THIRD-PARTY-NOTICES.txt`: the Linux `.deb`, tarball, AppImage and Flatpak, the Windows
  MSI, NSIS, ZIP and MSIX, and the Python wheel (#2). The install step fails on a shipped binary
  with no license source; `ci-release.sh` and `Build-Windows.ps1` check every package for the list.
- Linux packages install `images/logo.svg` as the scalable hicolor icon beside the 256 px PNG, and
  `ci-release.sh` checks both logo files byte for byte in every `.deb`, tarball, Flatpak and AppImage.
- `kataglyphis::log` with levels: release (`NDEBUG`) builds print warnings and errors only, Debug
  builds everything; `ACCELERANTGINE_LOG_LEVEL` and the CLI's `--log_level` override it (#1).

### Changed

- A develop push runs the hub's PowerShell lint and complexity workflow once: `windows-x64.yml` no
  longer calls it beside `powershell-quality.yml`.

- The packaged inference demo defaults to its package's GPU provider for NVIDIA and AMD builds;
  CPU builds and the library API still default to CPU, and ``--device cpu`` remains available.
- Dependencies from the hub's local Renovate run: the fuzztest, Google Benchmark, nlohmann/json
  and spdlog submodules at their default-branch tips (2026-10-24 to 2026-10-27), and refreshed
  `Src/rusty_code/Cargo.lock` (cc 1.10.0) and `uv.lock` (pytest 9.2.0).
- Install ONNX Runtime's original license and notices from the DLL-matched image wheel;
  verify the Windows install tree, ZIP and MSIX.

- Install the Windows CMake formatter from ANTfrastructure's locked uv tool project.
- Lock Python documentation and wheel-test dependencies with uv, retaining the editable theme from
  ANTfrastructure's nested DocumANTation submodule and the local Renovate update path.

### Fixed

- Windows GPU packages name OpenSSL, libjpeg-turbo, libpng, zlib, libSRTP and OpenH264 in their third-party notices, with each licence text; the GPU images ship these DLLs and the notices check stopped every GPU package without them.
- `WindowsCiQualityReuse.Tests.ps1` reads the standalone `powershell-quality.yml`, the one caller of the
  hub's PowerShell quality workflow since `windows-x64.yml` stopped calling it.
- Register MIGraphX with explicit device and memory options, avoiding a quoted empty model-cache
  path produced by the legacy provider-options conversion.

- Linux GPU profiling checks the demo and provider from the finished AppImage as well as the
  tarball, so an AppImage demo or provider failure cannot pass the hardware gate unnoticed.

- Linux GPU hardware profiling waits for the clean-host package checks to pass,
  so a failed package startup does not consume a GPU runner or produce a profile.

- Run the Windows GPU candidate startup check with only system DLL paths and a fresh
  GStreamer registry, so an installed SDK cannot mask missing package dependencies.

- A suite finds the tiny GenAI model beside itself once its configure-time path is gone: the Windows
  debug run starts the suites from a moved build tree, looked in the working directory and aborted.
- The Windows test bundle walks the staged GenAI DLL's own imports: GenAI is loaded at run time, so
  the suites' walk missed its `msvcp140_atomic_wait.dll`, and the arm64 device check refused the bundle.
- The C API header is fenced from clang-tidy's fixes: the Windows lane rewrote its declarations into C++
  trailing returns, which the C17 consumer could not compile.
- The time to the first token includes the prefill: the clock starts before the prompt is encoded,
  not after GenAI took it in.
- The text C API compiles under GCC 16, which needs `<functional>` and `<typeinfo>` visible where
  it instantiates `std::function`; an import of the module that includes them is not enough.
- The arm64 packages list libpisp, which libcamera builds for its Raspberry Pi pipeline; the notices
  step had failed every arm64 package since it landed.
- Restore the Linux lanes: `cmake/SystemLibDependencies.cmake` is cmake-formatted again, and
  ANTfrastructure's `CPackCommon` is included at top level, because its include guard kept the
  package closure's script paths in `Src/`'s scope and `cpack` ran `bash` on an empty path.
- Pass the Windows Pester job's formatter-wiring check an absolute script path; the hub's check
  resolves a relative one against the hub checkout and failed the job.
- Stop shipping the placeholder `LICENSE.rtf` in the Python wheel; only `LICENSE` is a wheel license file.
- Route the library's and the CLI's progress messages through the logger instead of printing them
  unconditionally.
- Fail selected MSIX packaging when its SDK tool, manifest or project logo is missing; keep explicit `-SkipMSIX`.
- Embed the project icon into the Windows CLI and demo using ANTfrastructure's shared CMake resource helper.
- Include and verify the project license in the Windows MSIX payload.
- Reuse ANTfrastructure's Windows AST reader in the ONNX Runtime build-wiring suite, so malformed
  build scripts fail before their steps are inspected.
- Route the Windows x64 PowerShell lint job through ANTfrastructure's reusable quality workflow,
  so the pinned analyzer uses the shared retrying Gallery installer.
- Use ANTfrastructure's shared value-option parser in eight Linux CI entry scripts; one local
  option map preserves each lane's flags and defaults, and a lint job tests it before builds.
- Share one Windows media-runtime staging sequence across Debug, Profile and Release while
  retaining the test-only plugin and ORT placement in Debug and Profile.
- Route both Windows container wrappers' root source exclusions through ANTfrastructure's
  shared selector, preserving their exact and wildcard build-output skips.
- Keep Windows x64 and arm64 container checkouts at direct submodules so the shared hub's
  nested documentation cycle cannot fail the build before it starts.
- Stage Windows GStreamer DLLs once through ANTfrastructure's media closure, including the
  image's `C:\runtime\bin`; the shared module keeps ONNX Runtime and DirectML bytes tied to the
  chain build, while missing GStreamer still emits a warning.
- Use the shared Windows Git helper when Renovate runs in WSL on a Windows checkout; its CRLF
  `.gitmodules` no longer appears locally edited during hub bootstrap.
- Convert GStreamer RGB/RGBA bytes to normalized RGB NCHW floats before inference, honoring
  padded rows and plane offsets. Reject invalid buffers, support explicit stretch/letterbox
  mapping, and use the same preprocessing in synchronous and asynchronous detection.
- Reject non-tensor and non-FLOAT ONNX outputs before reading their storage; invalid output
  types and shapes now return explicit errors instead of being copied as floats.
- Keep asynchronous detection failures observable through an error callback and `last_error()`.

### Changed

- The shared Renovate driver now checks every direct submodule against its remote default branch
  and initializes missing checkouts when applying. The FUZZTEST release setting remains for
  the separate branch-sync command. The wrapper can bootstrap an absent tooling hub for a real
  apply.
- Verify the Renovate wrapper and shared config in CI; the default local run now includes
  custom CMake pins through the hub driver.
- Add shared CI quality reports, Ruff/ty analysis, PowerShell lint and complexity reporting,
  and a manual Python refactor preview. Generated reports stay under ignored `logs/`.
- C++ preprocessing tests consume ModelANT's pinned `contracts/inference-v1.json`, shared with
  the Python and Rust implementations. Model weights remain checksum-pinned release assets.
- Append `InvalidOutputType` and `InvalidOutputShape` to the ONNX error enum and expose them in
  Python. The C API remains unchanged; OmniAccelerANT receives the C++ behavior after its
  AccelerANTgine pin moves.
- Add stride/offset fields to `FrameMetadata` and preprocessing policy to `YoloConfig`.
  Rebuild C++ consumers alongside the library because those public struct layouts changed.
- Rust toolchain setup uses ANTfrastructure's shared Corrosion CMake module; this repository
  keeps its own crate and feature choices.
- **The README header shows AccelerANTgine's own logo, `images/logo.svg`** (2026-10-21, owner):
  latte art in the shape of an ant, from the family set DocumANTation's
  `scripts/make_repo_logos.py` draws. `images/logo.png`, and `Engine_logo.png`, `Engine_logo.bmp`
  and `faviconNew.ico`, which the installers and the Linux desktop entry show, are rendered from it
  at their sizes (256, 256, 200 and 16 to 256 px).
- **The docs site shows AccelerANTgine's own logo** (2026-10-21, owner): `docs/source/conf.py` sets
  `html_logo` and `html_favicon` to `images/logo.svg` after `setup_theme()`, in place of the theme's
  shared wireframe.
- **nanobind a1c8924 → d2c66af (2026-10-20, Renovate `--apply`, owner-approved): its `master`
  was force-pushed.** a1c8924 ("Explain nanobind's threat model") is on no nanobind branch or tag
  any more, so `submodule-pins.yml` failed its reachability check (runs 39440347403,
  39454520052; hub issue Kataglyphis/ANTfrastructure#6). Upstream amended it as 7e66497, which
  also drops an unused `nb_func_check_redefined` and a `func_data` copy from `src/nb_func.cpp`;
  d2c66af adds a test fix on top. `ext/robin_map` stays at 4ec1bf1. The run was
  `renovate-local.sh --managers git-submodules --apply` in `:latest`, with a
  `RENOVATE_CONFIG` packageRule disabling every other gitlink, so nanobind alone moved. In
  `:latest` (x64), `ci-python-bindings.sh`: the cp314 wheel passes `Test/python` (14 passed,
  1 skipped, the free-threaded-only test); the cp314t wheel passes the hub's prover (the GIL
  stayed disabled) and `Test/python` (15 passed). In `:winamd64`,
  `Invoke-ContainerPythonBindings.ps1`: 386 of 386 steps with clang-cl, nanobind's stubgen
  importing the cp315 `_core`; the staged package passes `Test/python` on the host (14 passed,
  1 skipped).
- **Rust is in every build, with no switch** (2026-10-20, owner: every Rust feature is mandatory
  and permanent). The `RUST_FEATURES` cache option left `CMakeLists.txt`; `third_party/CMakeLists.txt`
  fetches Corrosion and finds cxxbridge, and `Src/CMakeLists.txt` imports, bridges and links
  `Src/rusty_code`, all unconditionally. `USE_RUST`, which no source read, is no longer defined for
  the library or the suites, nor passed to `clang++ --analyze`. `kataglyphis_link_rust_target_if_enabled`
  went with its four calls: the suites get `rusty_code` through the library's PUBLIC link.
  `CMakePresets.json` drops `RUST_FEATURES` from its three hidden bases, and drops the one Rust-less
  family, `windows-clang` with `x64-Clang-Windows-{Debug,RelWithDebInfo,Release,Profile}`, its two
  build presets and the `windows-clang-release-wix` package preset; no workflow or script used them.
  `Test/commit/rust_bridge_test.cpp` calls the crate's cxx export (42) and its `extern "C"` one
  (322), which nothing had called since 194fb4a (2025-10-06), so a build without Rust fails to link.
  OmniAccelerANT's plugin sets `RUST_FEATURES` before `add_subdirectory`; after its pin moves,
  nothing reads that line. In `:latest`, `ci-run-all.sh` clang: ctest 114/114 (ASan, UBSan) and
  106/106 (TSan), `static-analysis OK (4 gate(s))`, both wheels' `Test/python`, the four packages;
  gcc: 106/106; `ci-riscv64-test.sh`: the crate built for `riscv64gc-unknown-linux-gnu`, 114/114
  under QEMU. In `:winamd64`, the x64 build: 18 of 18 steps, and on the host the Release suites
  109 passed, 0 failed, 6 skipped (107 before: the two new tests). In `:winarm64`, the arm64 cross
  build (`Rust_CARGO_TARGET=aarch64-pc-windows-msvc`): 11 of 11 steps, both commit suites ARM64.
- **The Windows scripts take their config rows, the portable bundle and the staged verdict from the
  hub** (2026-10-19, hub 1a174d9c). `Build-Windows.ps1` and `Start-Windows.ps1` read a
  `Build-Windows.config.psd1` row through `Get-BuildConfigurationRow` (`BuildDirEnv`/`PresetEnv`
  applied), not their own lookups. The Portable Bundle step is `New-PortableBundle
  -RequireCompleteInstall`, then `Assert-ChainOrtTree` on its bundle: the same install, closure
  check and installer copy as the inline code it replaces, and the build now needs a hub with
  `New-PortableBundle`. `Start-Windows.ps1 -Config Release` grades the staged suites with
  `Assert-StagedTestVerdict`. `OrtProofWiring.Tests.ps1` fails when the bundle is proved before it is
  made or `-RequireCompleteInstall` goes. A clangcl-release `-StageTests` build in `:winamd64`: 7 of
  7 steps, the bundle complete as installed and G6-proved; with `intl-8.dll` withheld from
  `package-dlls` the step throws naming it. On the host, `Start-Windows.ps1 -Config Release` over that
  output: 107 passed, 0 failed, 6 skipped.
- **`ci-common.sh` has no fallback core any more** (2026-10-19). Without the hub it defined its own
  `info`/`warn`/`err`/`die`, `arch_oci`, `require_sudo`, `apt_update_once`, `apt_install` and
  `compute_jobs` and went on, and the `ci-*.sh` chain then failed at its first hub call (only
  `ci-init.sh` ran on them). Now it sources the hub's `01-core/common.sh` and `modules.sh` through
  `antfrastructure_path`, which stops with the `git submodule update` fix. In `:latest`: with the hub
  all of those functions are defined and `ci-init.sh` runs; with `ANTFRASTRUCTURE_DIR=/nonexistent`
  sourcing it exits 1, where the old file printed `using minimal fallbacks` and went on.
- **The clang-format gate takes the hub's pinned clang-format** (2026-10-19, hub 1a174d9c).
  `run-static-analysis-format.sh` grepped `clang-format --version` for `LLVM_RELEASE` itself; now
  the hub's `code_quality_require_pinned_clang_format` picks the clang-format of that release
  (`/usr/local/llvm-target/bin` first, then `PATH`) or fails the gate, and the check runs the binary
  it picked. In `:latest` over the committed sources: 0 of 41 files deviate; with only a 22.1.0
  clang-format to find, the gate fails with `No clang-format 23.1.3 (the hub's LLVM_RELEASE)`.
- **The generated-artifacts check is the hub's suite** (2026-10-19, hub c3fc7585 -> 1a174d9c).
  `scripts/windows/tests/Repo.GeneratedArtifacts.Tests.ps1` is gone; `windows-x64.yml`'s
  `pester-tests` job runs the hub's `shared/windows/tests/Repo.GeneratedArtifacts.Tests.ps1`, which
  reads this repo's pathspecs from `scripts/windows/generated-artifacts.txt`. Two of the old ones,
  `build*/` and `docs/test-results*/`, matched no file (git matches a wildcard ending in `/`
  against nothing), so a tracked file under them passed; they are `build*/*` and
  `docs/test-results*/*`, and the hub now refuses the old form. Under Pester 3.4.0 both cases pass
  here; in a clone with a planted `docs/test-results-unit/index.html`, which `.gitignore` does not
  cover, the generated-output case fails on it.
- **The demo's model comes through `models/models.lock` and the hub's fetcher** (2026-10-19, hub
  CON98). The lock pins `deim_dfine_n_coco.onnx`, its `.LICENSE` and its `.NOTICE` by URL and
  SHA-256, and `models/README.md`'s `curl` + `sha256sum -c` recipe is one call of the hub's
  `fetch-data-lock.py --lock models/models.lock`, which also fetches the two licence files and
  caches by hash. `.gitignore` keeps everything in `models/` but the README and the lock. In
  `:latest`: the three files land `0644` with the lock's hashes, the model byte for byte the old
  recipe's; a second run writes nothing; a tampered model is replaced from the cache; a lock whose
  hash differs from the download exits 1 and writes nothing.
- **`release.yml` calls the hub's `release-publish.yml`** (2026-10-19, hub 89b098c9 -> c3fc7585).
  Its `version` and `release` jobs are the two calls, `stage: check` and `stage: publish`; the lane
  jobs, the `dry-run` input and the concurrency group stay. The collector is the hub's
  `collect-release-assets.sh`, with this repo's choice as the `collect:` options, so
  `scripts/linux/collect-release-assets.sh`, its suite and `linux-x64.yml`'s `release-collector`
  job are gone; the hub's suite covers these options. Over the v0.0.3 release run's 7 uploads (97
  files) plus both docs-site uploads, in `:latest`, the hub collector gives the same 20 files as
  the old one and as the v0.0.3 release, and fails on a duplicate name and on no uploads.
- **The docs site goes through the hub's `build-docs.yml`** (2026-10-19, hub a447ef3c ->
  89b098c9). The clang x64 build uploads `docs/build/html/` as `accelerantgine-docs-site` instead
  of deploying it, and `linux-x64.yml`'s new `docs` job hands that artifact to the hub workflow: it
  adds the hub's `.htaccess` (HTTPS redirect, HSTS, the FTP state file not served) and 404 page,
  fails on a dead internal link or anchor, and publishes only on a push to `develop` or `main`.
  Every event but a dispatch used to deploy, pull requests included. `reusable-linux.yml` and its
  callers drop `SERVER`/`USERNAME`/`PW`, which the `docs` job maps onto the hub's `FTP_*`;
  `collect-release-assets.sh` skips both uploads of the site. Built with `ci-docs.sh` in
  `:latest` and staged as the `docs` job stages it, coverage pages included: 407 documents, 0 link
  findings, `.htaccess` and `404.html` in the site.
- **The Linux packages carry the image's own GStreamer** (2026-10-17, owner: never the distro's).
  The `.deb` took `libgstreamer*1.0-0 (>= 1.26)` from the distro and its plugins with them; now the
  libraries and the plugins the pipelines and `webrtcsink` load travel in `lib/accelerantgine`, and
  the library points GStreamer at them alone when it finds them there. `AccelerANTgine --gst_check`
  lists every element's plugin file and fails on a missing or foreign one; the clean-host jobs run
  it instead of `--version`, on runners with no GStreamer at all.
  Proven on a Raspberry Pi 5 (Debian 13, glibc 2.41): the arm64 `.deb`, tarball and AppImage list all 15
  elements from their own `lib/accelerantgine/gstreamer-1.0`, and `--webrtc --source test` reaches
  `PLAYING`.
- **The Linux packages take the host's glibc when it is new enough** (2026-10-17, hub b9e451da ->
  27bf5334). `bin/AccelerANTgine` used the bundled loader and glibc 2.43 on every host, so on a distro
  newer than the build image the distro's own GStreamer, built against its newer glibc, would not
  have loaded (the app flatpak of OmniAccelerANT aborted that way). The launcher now reads the host
  loader's version and runs the program itself on 2.43 or newer, and keeps the bundled loader for
  Debian 13 and Ubuntu 24.04; glibc moved to `lib/accelerantgine/glibc`.
  `KATAGLYPHIS_BUNDLED_GLIBC=1` forces the bundled path. The pin move also brings the hub's
  large-files gate (`large-files.allow` is in) and the README ant.
- **The family's ant replaces the old logos** (2026-10-17, owner: one icon in every repository):
  `images/logo.png` in the README, and `Engine_logo.png`, `Engine_logo.bmp` and `faviconNew.ico`,
  which the installers and the Linux desktop entry show. `faviconNew.ico` now holds 16 to 256 px,
  where it had 16 px only, and `Engine_logo.png` is 256 px, the size of the `hicolor/256x256`
  folder it is installed into (it was 200 px).
- **The README is a short overview** (2026-10-19, owner: every README in the family, the hub's
  `repository-family.md` § *The README rule*). It keeps the header, the badges, the docs site, six
  highlights, a quick start and a table of the guides, all with absolute URLs, since it is the
  wheels' long description. What it carried moved to the Sphinx pages: installing a release, the
  Rust features and the Python bindings to `getting_started.rst`; the suites and lanes, profiling,
  static analysis, the tool lists and the literature to `development_workflow.rst`; the features,
  the dependencies and CI's compilers to `overview.rst`; the direct `Build-Windows.ps1` run to
  `windows_workflow.rst`. Contributing, contact and licence are the hub page's; the Renovate
  commands stay in `AGENTS.md` § 4. Two claims did not move: the arm64 GCC job waits on no image
  fix (green since run 36568033223), and `cargo install cxxbridge-cmd` is not needed, because
  `corrosion_add_cxxbridge` builds the version `Cargo.lock` names when `PATH` has no exact match.
  The release section says that the packages carry their own GStreamer after v0.0.3.
- **`AGENTS.md` and `BACKLOG.md` link the hub instead of restating it** (2026-10-19). ANTfrastructure
  5a1518de -> a447ef3c brings `doc-dupes --against-hub`, on here through `doc-dupes-hub.allow`
  with one row, the owner's docs rule. The CI rule, Renovate, the bootstrap copies, the history
  rewrite, the image's clang and GCC, the packaged GStreamer, the riscv64 lane and the backlog
  markers link the hub page that owns them; this repo's lanes, commands and numbers stay. Three
  claims were wrong: the CMake module path takes this repo's `cmake/` first (PowerShell resolves
  the hub first), the lint wrapper runs eight gates, not seven, and the hub's large-files gate
  limits tracked data files to 500 KiB beside the `.gitignore` guard.
- **The docs site uses the family theme through `setup_theme()`** (2026-10-19). `conf.py` loaded
  DocumANTation's frozen `conf_base.py` by file path and symlinked its `custom.css`; it now calls
  `sphinx_kataglyphis`, which `requirements.txt` installs from the hub's nested DocumANTation
  (4866eae): the family logo and favicon, a title without the doubled "documentation", the brand's
  code colours, and Markdown links that resolve. graphviz, inheritance diagrams, breathe, exhale,
  the version from `CMakeLists.txt` and `linkcheck_ignore` stay. The docs venv needs Python 3.14.
  `lint-gates.yml` drops its `submodules: 'recursive'`, which only the symlink needed and which is
  the hub's default anyway.

### Fixed
- **The docs no longer say the CI image has no `perf`.** `:latest` carries `linux-perf`
  7.0.0-38.38 (checked 2026-10-19); CI records nothing because the lane's uid 1001 has no
  capabilities under `--privileged` and the runners set `perf_event_paranoid` to 4 (the probe
  exits 255 on every Linux leg). `AGENTS.md` § 4 and `development_workflow.rst` say so.
- **The docs site names the library's version** (live-site audit, 2026-10-19): it said 0.0.1
  while `CMakeLists.txt` declares 0.0.3, since `docs/source/conf.py` hard-coded the release. It
  now reads the `VERSION` of the first `project()` and fails the build when there is none.
- **The docs index no longer links `py-modindex.html`**, a 404 on the live site: no page
  documents a Python module, so Sphinx writes no module index.
- **The API page's tree views reach their anchors** (live-site audit, 2026-10-19: 77 dead). Exhale
  links a label with its case and dots kept, while docutils lowercases the id and turns the dots
  into hyphens; an `include-read` hook rewrites the two tree views, the family theme's since
  DocumANTation a58ae23, so `conf.py` no longer carries a copy. An offline crawl of the site
  `ci-docs.sh` builds in `:latest` finds 0 dead anchors, against 77 before.

## [0.0.3] - 2026-10-17

### Added
- **Windows arm64 ships a setup `.exe` too** (2026-10-17), as x64 always did. NSIS has no arm64 stub,
  so it is the same x86 stub, which Windows on Arm runs emulated; the arm64 build used to drop it
  because the hub's arch gate refused that stub. The gate now reports an NSIS installer instead of
  failing it, and the `windows-11-arm` job installs it silently, checks that every installed binary
  is ARM64, starts `bin/AccelerANTgine.exe` from the install directory and uninstalls it again
  (`installed-run-command`). The hub moves to 6ea38c48. Owner rule of the same day: every release ships
  Windows arm64 installers next to the x64 ones.

### Changed
- ANTfrastructure 6ea38c48 -> a8547b0d (the Linux chain's sccache S3 level) and NLOHMANN_JSON
  0e95fe82 (6cd5559). The version is 0.0.3 in `CMakeLists.txt` and `pyproject.toml`, so the MSI,
  the MSIX (0.0.3.0) and the wheels say it too.

## [0.0.2] - 2026-10-17

### Fixed

- 2026-10-16 — **The Linux packages start outside the build image.** 0.0.1's `.deb`, tarball and
  AppImage started nowhere else: the executable had no RUNPATH to its own `lib/`, and GCC 16.2's
  `libstdc++` (`GLIBCXX_3.4.36`, newer than any distro's) and the chain ONNX Runtime were neither
  bundled nor declared. ANTfrastructure's `kataglyphis_install_linux_closure` now puts them in
  `lib/accelerantgine/` (ORT byte for byte, as G6 grades it) together with the image's loader
  and glibc 2.43, and `bin/AccelerANTgine` is a launcher that starts the program through them
  (`LOADER`, 2026-10-17). The `.deb` takes only GStreamer ≥ 1.26 from the distro. Measured on a
  Raspberry Pi 5 with Debian 13 (glibc 2.41): the `.deb`, the tarball and the AppImage start;
  and in Ubuntu 26.04. 14 MB each instead of 0.3 MB.
- 2026-10-16 — **A clean-host job proves it**: after each Linux lane, `ubuntu-26.04` and
  `ubuntu-26.04-arm` install the `.deb` with apt, check every installed ELF with `ldd`, and start
  `AccelerANTgine --version` from the `.deb`, the unpacked tarball and the AppImage.
- 2026-10-17 — **The MSIX carries the release's version.** It was always `0.0.1.0`: the
  packaging read only a `VERSION.txt`, which this repo has not got, while CPack stamps
  `CMakeLists.txt`'s `project()` VERSION. ANTfrastructure's `Get-PackageVersion` now reads the
  latter too, so an installed MSIX upgrades.

## [0.0.1] - 2026-10-16

### Added

- 2026-10-11 — **Linux builds and ships the Python bindings twice: `cp314-cp314` and the
  free-threaded `cp314-cp314t`.** No Linux lane built them before. Now the clang leg of
  `linux-x64.yml` and `linux-arm64.yml` runs `scripts/linux/ci-python-bindings.sh`, which builds
  both wheels with scikit-build-core against the image's interpreters (`3.14+gil`, and `3.14t`
  from `/opt/python-freethreaded`). Each wheel goes into its own venv and runs `Test/python`, and
  they upload as `python-wheels-<arch>`. Before its tests, the free-threaded wheel must pass the
  hub's `free-threaded-wheel.py prove`, and `test_import_keeps_the_gil_disabled` asserts
  `sys._is_gil_enabled() is False`. Both fail without `FREE_THREADED`, which
  `nanobind_add_module` now passes: measured, the prover named `kataglyphis_inference._core` as
  re-enabling the GIL. `pyproject.toml` declares `Free Threading :: 2 - Beta`. It also builds
  `kataglyphis_python_stub`, since the install rules ship `_core.pyi`, which a wheel build never
  wrote before (`file INSTALL cannot find .../_core.pyi`). GStreamer and ONNX Runtime come
  from the image, so the wheels are `linux_<arch>`, not auditwheel-repaired.

- 2026-10-03 — **The arm64 lane runs the Debug (ASan) suite on a device and gates the runtime
  bundle per push.** `windows-arm64-cross.yml` builds `clangcl-debug` too (VS 2026's toolset
  carries Microsoft's aarch64 ASan runtime, which the hub's `Sanitizers.cmake` picks by
  `CMAKE_SYSTEM_PROCESSOR`), stages `commitTestSuite-debug.exe` with that runtime beside it for
  `windows-11-arm`, and sets `bundle-artifact-name`: the hub's build job packs the image's
  `C:\runtime` and a third job runs `Test-Arm64Bundle.ps1` over it - the bundle's device half,
  previously a manual run.
- 2026-10-01 — **Test suites that test the library** (owner decision 2026-10-01). The old
  ones were placeholders (`EXPECT_EQ(1, 1)`, a fuzz test of `1 + 2 == 2 + 1`, benchmarks of
  `std::string`); none called the library, and llvm-cov read `Src/` at 0.00% on every lane.
  - `Test/commit` (`commitTestSuite`, 96 tests): the C API; the TOML and JSON config
    parsers, every rejection path included; the ONNX engine on models the tests write
    themselves; YOLO decoding; GStreamer frames through `appsink` and `appsrc`; and the
    WebRTC stream config, its validation and a start against a refusing server.
  - `Test/compile` (`compileTestSuite`, 7 tests): the embedder contract. The C header
    compiles as C17, `import kataglyphis.c_api` reaches the same symbol, every module imports
    into one TU, the owners are move-only and the error codes keep their numbers.
  - `Test/fuzz` (`fuzzTestSuite`, was `first_fuzz_test`, 8 FuzzTest properties): both config
    parsers on arbitrary bytes, unsigned settings that round-trip or are rejected, the
    stream-name mapping, the COCO table, and the YOLO decoder on arbitrary floats.
  - `Test/perf`: benchmarks of both parsers, `run_inference`, YOLO detection with NMS at
    0/64/512 candidates, and `pull_sample`.
  - No model is checked in: `Test/common/kataglyphis_test_support.h` encodes the ONNX
    protobuf, and the shipped TOML config is compiled into the suites.
  - Every lane runs them: Linux x64/arm64 clang (ASan + UBSan, then TSan) and GCC, riscv64
    under QEMU, Windows x64 in Debug (container and host) and in Release (staged, on the
    host: `windows-x64.yml` passes `-StageTests` and `Start-Windows.ps1 -Config Release` runs
    them), and Windows arm64 in Release (`KATAGLYPHIS_RELEASE_TESTS` now also builds fuzz and
    perf; `tests.json` lists all four).
  - Measured locally in `:latest`: 111 ctest entries plus 8 fuzz properties under ASan +
    UBSan, 103 under TSan, 103 with GCC. `Src/` line coverage: llvm-cov 74.6% (1846 lines,
    `inference_demo.cpp`'s unreachable 259 included), gcovr 68.5% of 1655 lines (the CLI's
    152 included); before: 0.00% and `0 out of 0`.
  - `linux-debug-GNU` sets `myproject_ENABLE_COVERAGE`, so the GCC lane's gcovr step measures.
  - Every ctest run refuses an empty tree: `--no-tests=error` in the Linux scripts,
    `CTEST_NO_TESTS_ACTION=error` in `Build-Windows.ps1`.
  - The Windows Debug and Profile trees get four GStreamer plugins in
    `lib\gstreamer-1.0`, where GStreamer looks beside `bin\`, so the frame-path tests run
    there, and so do the staged Release suites (arm64 and x64) in their own
    `lib\gstreamer-1.0`; `Start-Windows.ps1 -Config Debug` runs the fuzz suite instead of
    reporting it.
  - Not enabled: `-RunWebRtcSmoke` on Windows x64. The Windows image has neither
    `webrtcsink` nor `gst-webrtc-signalling-server` (no gst-plugins-rs).
  - The packaged Release tree stays clean with the suites in it: FuzzTest is added
    `EXCLUDE_FROM_ALL` (its ANTLR install rule failed `cmake --install`, and its JSON
    grammar ran an arm64 generator on the x64 host), and gtest gets `INSTALL_GTEST OFF`.
    Since CON43 the arm64 install tree had carried gtest's headers and static libraries.

- 2026-10-01 — The arm64 cross lane runs tests on `windows-11-arm` (hub CON43).
  - `Build-Windows.ps1 -StageTests` builds the commit and compile suites in
    Release (new CMake option `KATAGLYPHIS_RELEASE_TESTS`, default OFF).
  - It stages them with their DLL closure in `dist\windows-<arch>-tests`,
    together with the hub's `Invoke-StagedTests.ps1` and a `tests.json`.
  - `windows-arm64-cross.yml` passes `-StageTests`, `test-artifact-dir` and
    `test-command`.
  - The product and its installers are unchanged: the suites install nothing.
  - Measured on x64 in `:winamd64`: 2 suites with 3 closure DLLs,
    `TESTS: passed=4 failed=0 skipped=0`.

- 2026-09-25 — `.github/workflows/windows-arm64-cross.yml` ("Windows arm64 · cross
  build + run", owner decision 2026-09-25), a thin caller of ANTfrastructure's
  reusable `container-ci-windows.yml`. `Build-Windows.ps1 -TargetArch arm64
  -BuildTargets clangcl-release` builds in the family image's arm64 bundle, the
  hub's arch gate grades `dist/windows-arm64`, and `windows-11-arm` runs
  `bundle/bin/AccelerANTgine.exe`. Verified locally in the bundle: 6/6 steps, 22
  arm64 binaries, no unresolved import, the `aarch64` MSI/ZIP and the arm64 MSIX.
  The first run caught the arm64 redist's ARM64EC `vcruntime140_1.dll` in the
  package; the hub's CPack module now leaves it out.
  Also fixed on the way: an error outside every build step was logged and the
  script still exited 0; it exits 1 now.
- 2026-09-14 — `.github/workflows/lint-gates.yml` plus
  `scripts/linux/run-lint-gates.sh`: shellcheck, actionlint, gitleaks and ruff
  over this tree. Before it the repo ran no lint gate of any kind while
  `linux_run.yml` deployed over FTP with three repository secrets.
- 2026-09-14 — `.github/workflows/submodule-pins.yml`, running ANTfrastructure's
  shared `Submodule.Pins.Tests.ps1` on every push that touches `.gitmodules` or
  `third_party/**`.
- 2026-09-15 — `.github/workflows/windows_run.yml` gained the PowerShell lint
  gate (`Invoke-Lint.ps1`, PSScriptAnalyzer 1.25.0) and a `pester-tests` job for
  `scripts/windows/tests/`.
- 2026-09-15 — `scripts/windows/Start-Windows.ps1`, one entry point replacing
  `Start-Debug.ps1`, `Start-Profile.ps1` and `Start-Release.ps1`, and
  `scripts/windows/Build-Windows.config.psd1`, the build-directory/preset table
  both of them read.
- 2026-09-15 — `scripts/windows/tests/Repo.GeneratedArtifacts.Tests.ps1`, which
  fails if a generated artifact is in the index — the guard `.gitignore` alone
  cannot be, because a rule does nothing once a path is already tracked.

### Changed

- 2026-10-16 — **Every push to `main` releases `v<version>`, and only when all five lanes are green**
  (`release.yml`, the family's rule in [ANTfrastructure's `branch-and-release-strategy.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/branch-and-release-strategy.md)).
  The version is `CMakeLists.txt`'s `project()` `VERSION`, read by the hub's `version_util.sh`
  (15bc7d6c, this repo's new hub pin). `scripts/linux/collect-release-assets.sh` gathers each
  lane's packages: the `.deb`, AppImage, flatpak (renamed per arch) and tarball of both Linux
  arches, the four Python wheels, and the MSI, MSIX and zip of both Windows arches plus x64's
  installer, never a file from a portable `bundle/`. Checked on the 2026-10-16 uploads: 13 files,
  141 MB, Linux arm64 aside. Its suite runs with Linux x64 on every push. The Linux packages now
  upload as `linux-packages-<arch>`, since one release run holds both arches. `gh workflow run
  release.yml --ref develop -f dry-run=true` runs it all on `develop` and publishes nothing.

- 2026-10-16 — **A push runs Linux x64 and the gates; Linux arm64, Linux riscv64, Windows x64 and
  Windows arm64 run on request**, the family's CI rule ([ANTfrastructure's
  `branch-and-release-strategy.md`](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/branch-and-release-strategy.md)) that OmniAccelerANT and OxidANT already follow.
  `on-request.yml` starts the lanes a pushed commit message asks for with the ci token
  (`windows`, `arm64`, `riscv64`, `all`), and every lane keeps its Run workflow button. Each
  lane's concurrency group names the lane and its caller, so a push, a request and a run by hand
  never cancel each other.

- 2026-10-15 — **The library carries no `main()` any more.** `Src/inference_demo.cpp`, the demo
  `models/README.md` runs, was compiled into `libAccelerANTgine` (and every embedder, the
  OmniAccelerANT plugin among them) as an unreachable `main` at 0 % coverage. It is the
  `AccelerANTgine_demo` program now, built like the CLI when this is the top-level project and
  ONNX Runtime is found. Checked in OmniAccelerANT's plugin build: the rebuilt
  `libAccelerANTgine.so` has no `main` symbol, and the plugin's seven gtests pass.

- 2026-10-15 — **The Linux test lane fails on a skipped test and on any UBSan report.**
  ctest's "100% tests passed" counts a gtest skip as a pass, and the Debug presets build
  UBSan recoverable, so a report printed and the test passed. `ci-build-and-test.sh` now
  exports `UBSAN_OPTIONS=halt_on_error=1` and fails on any `<skipped>` in its JUnit file,
  naming the tests; on Linux the image carries every dependency. Checked on a two-test
  ctest project in `:latest`: one skip, "100% tests passed", and the new check counts it.
- **No model is tracked; the default is DEIM-D-FINE-N (Apache-2.0)** (2026-10-14, owner).
  The AGPL-3.0 `models/yolo26n.onnx` left the tree; the demo's default and the shipped
  `inference_config.toml` name `models/deim_dfine_n_coco.onnx`, which `models/README.md`
  fetches from [ModelANT](https://github.com/Kataglyphis/ModelANT)'s release and checks by
  SHA-256. `.gitignore` keeps `*.onnx` without an exception.
- **`YoloDetector` reads end-to-end exports** (2026-10-14). `YoloConfig::output_layout` picks
  the row layout: `CenterObjectnessScores` (YOLOv5, the default and the old behaviour) or
  `CornersScoreClass` (x1, y1, x2, y2, score, class index: DEIM, YOLOv10), which the demo
  sets for its default model. A corner row needs a finite score over the threshold, a known
  class and ordered finite corners; `CornerRowsDecodeScoreClassAndScale` proves each case on
  a generated model. Before, the YOLO26n default was decoded as YOLOv5 rows and gave no
  usable box.
- **pre-commit 4.6.2 → 4.7.0, `Src/rusty_code/Cargo.lock` to its newest in-range releases,
  cxxbridge-cmd floor 1.0.205 (2026-10-13, the Renovate report).**
  - `cargo update` moves 20 packages, among them cxx and cxx-build 1.0.202 → 1.0.205, cc
    1.8.0 and syn 3.0.9. OxidANT's lock resolves cxx 1.0.205 the same day, so the
    `CXXBRIDGE_CMD_VERSION` floor in `third_party/CMakeLists.txt` follows both locks again.
  - Measured in `:latest` (x64), privileged as CI runs it: `ci-build-and-test.sh --compiler
    clang` passes 111/111 Debug tests under ASan + UBSan, `fuzzTestSuite` 8/8 and 103/103
    under TSan, with `cargo install` taking cxxbridge-cmd 1.0.205. `cargo test --locked` and a
    release build of `Src/rusty_code` pass, pre-commit 4.7.0 installs from `requirements.txt`
    and validates `.pre-commit-config.yaml`, and `run-lint-gates.sh --ratchets` passes.
- **The hand-written C++ is formatted with clang-format 23.1.3, and the Linux lanes fail on
  format drift (2026-10-11, hub CON71).**
  - The image's `clang-format` moved from LLVM 21 to the pinned LLVM 23.1.3. Under it, 20 of
    the 39 tracked C/C++ files under `Src/`, `Test/`, `Bindings/` and `cmake/` deviated from
    `.clang-format`; under 21.1.8 it was 17. All 39 pass now, and a second run changes nothing.
  - The diff is whitespace only. In all 20 files, clang's raw token stream is identical,
    including every literal. No space appeared or vanished inside a macro argument, where `#`
    would stringify it. No `#define` switched between object-like and function-like.
  - `run-static-analysis-format.sh` used to rewrite `Src/` in place. Now it checks all 39 files
    with the hub's `code_quality_check_clang_format`. It fails on one deviating file, and on
    any clang-format other than the hub's `LLVM_RELEASE`, because 21.1.8 still flags 7 of the
    swept files. Windows' `Build-Windows.ps1` still rewrites in place.
  - Measured in `:latest` (x64), privileged as CI runs it:
    - `ci-build-and-test.sh --compiler clang` passes 111/111 Debug tests under ASan + UBSan,
      `fuzzTestSuite` 8/8, and 103/103 under TSan.
    - `run-static-analysis-format.sh` passes all four gates.
    - `ci-python-bindings.sh` builds both wheels and passes `Test/python` on each.
    - `run-lint-gates.sh --ratchets` passes.
- **GSL v4.2.2 → v5.0.1 (major), nlohmann/json to its develop tip 367336c8,
  upload-artifact v7.0.1 → v7.0.2 (2026-10-07, the evening Renovate report).**
  - GSL 5 keeps the `GSL` target and `Microsoft.GSL::GSL` alias, and no source here
    includes a GSL header, so the major needed no code change.
  - `requirements.txt` is pinned with `==`, to the versions uv resolves for it today. Unpinned,
    Renovate skipped all ten rows as `invalid-value` and never checked them.
  - Measured in `:latest` (x64), privileged as CI runs it: `ci-build-and-test.sh --compiler
    clang` passes 111/111 Debug tests under ASan + UBSan, `fuzzTestSuite` 8/8 and 103/103
    under TSan, and the fetched tree is GSL 5.0.1. `run-lint-gates.sh` passes.
- **abseil 20260526.0 → 20260817.0, GSL v4.2.1 → v4.2.2, cxxbridge-cmd's floor 1.0.191 →
  1.0.202 (2026-10-07, from the Renovate report).**
  - The abseil pin now sits above the 20260526.0 that FuzzTest 2026-06-29 pins. The
    coupling in AGENTS.md § 3 is restated as what it is, a floor, as BeschleunigerBallett
    already words it: "must move together" was stricter than the failure it guards
    against, which is an Abseil older than FuzzTest's.
  - The cxxbridge-cmd floor now equals the cxx both locks resolve (1.0.202 in
    `Src/rusty_code` and in OxidANT).
  - Measured in `:latest` (x64): `ci-build-and-test.sh --compiler clang` (111/111 Debug
    tests under ASan + UBSan, `fuzzTestSuite` 8/8, 103/103 under TSan) and
    `--compiler gcc` (103/103). The configure step installed and used cxxbridge-cmd 1.0.202,
    and the fetched trees are GSL v4.2.2 and abseil 20260817.0.
- **spdlog is built PIC and hidden (2026-10-05)**, like the nlohmann and toml module targets:
  it is linked into `libAccelerANTgine.so`, whose own symbols are hidden. GNU ld, lld and
  mold 3 had accepted the non-PIC objects by binding them locally; mold 2.x refused them.
  Measured in `:latest`, before and after alike: Release exports 179 symbols and Debug 604,
  no spdlog/fmt symbol among them, no TEXTREL, 111/111 Debug (ASan + UBSan) tests, under all
  three linkers.

- 2026-10-02 - **clang-tidy analyses every `Src/` TU again** (hub CON10). The image's
  patched LLVM ships `clang-tidy.exe` beside `clang-cl.exe` and reads clang-cl C++23 BMIs, so
  `Build-Windows.ps1`'s own-tidy branch sets `ModuleImportPattern = '(?!)'` instead of leaving
  the `import kataglyphis` skip: module implementation units and importers are analysed too.
  Without a sibling tidy the step keeps the broad BMI skip (the PATH tidy cannot read them).
- 2026-10-01 - **The C++ module API exports what it declares.** The eight factory functions
  (`create_{video,camera}_inference_pipeline`, `create_{camera,video}_detection_pipeline`,
  `create_{libcamera,v4l2,test}_webrtc_stream`, `create_webrtc_stream_from_config`) and
  `TensorShape` were exported from their modules but not from the shared library, so an
  importer failed to link them (`total_elements()` is defined in the interface and is not
  inline there). The C ABI (`kataglyphis_add`) is unchanged.
- 2026-10-01 — `parse_webrtc_config` rejects valid JSON that is not an object
  (`InvalidValue`); before, `[]` or `42` parsed as all defaults.
- 2026-10-01 — A five-value YOLO row (no class scores) reports its objectness as the
  confidence; it used to report the square.
- 2026-10-01 — **Every CMake pin is reproducible, and the hub's Renovate preset reads it** (hub CON46).
  - googletest moves from the archive of commit 56efe398 to the `v1.18.0` tag archive. That release
    contains the commit, 100 commits later, and Renovate tracks a tag where it skips a commit.
  - Corrosion moves from `GIT_TAG master` to commit `c4786e7a`, which is today's master.
    v0.6.1 lacks the `CARGO_HOME` and cxxbridge-cmd fixes after it; move to the next tag.
  - `.github/renovate.json` drops its own CMake manager: the preset reads the same pins,
    and two managers would report each pin twice, which `--apply` refuses.
- **The ONNX Runtime proof is the hub's `WindowsOrtPayload.Common`** (hub `73a8dd74`,
  2026-09-25). `WindowsOrtBundle.Common` and its cases moved there: `Copy-ChainOrtLib`
  is `Copy-ChainOrtBeside -All`, `Assert-BundleChainOrt` is `Assert-ChainOrtTree`
  (`-ExeDirectory`/`-DllDirectory` are `-OrtDirectory`, the Python package's waiver
  `-WaiveUnresolved`). The hub's proof also refuses an ORT-family DLL that the chain
  ORT or GenAI install has not got, and a `DirectML.dll` of other bytes.
  `OrtProofWiring.Tests.ps1` keeps the one case that is this repo's: the install
  tree is proved after `--install` and before `--target package`.

- 2026-09-25 — **MSIX signing goes through the hub's `-Sign -SigningRoot`.** The
  MSIX step signs with a `*.pfx` at the repository root and `MSIX_PFX_PASSWORD`, as
  before, but through `Invoke-MsixPackage` rather than a direct `Invoke-MsixSign`
  call. That call worked around the hub's old `-Sign`, which searched the staging
  directory's parent. Needs the hub commit where `-Sign` takes `-SigningRoot`.
- 2026-09-25 — **`windows-x64.yml` is a thin caller of the hub's reusable
  `container-ci-windows.yml`**, like `windows-arm64-cross.yml` (the family's
  thin-caller step, after OxidANT's). The container build is `Build-Windows.ps1
  -BuildTargets clangcl-debug,clangcl-profile,clangcl-release` over the hub's
  bind mount; the lane's `host-command` runs `Start-Windows.ps1` for each
  configuration on the runner host. The PowerShell lint gate is its own
  `lint-powershell` job, and the Pester suites keep theirs. One artifact,
  `AccelerANTgine-windows-x64` (`dist/windows-x64`, the NSIS installer now
  included in its `packages`), replaces `windows-installers-container`.
- 2026-09-25 — **the x64 packages carry the same DLL closure as arm64** (owner
  decision 2026-09-25; the x64 MSI, ZIP and MSIX were thinner). clangcl-release
  fills `KATAGLYPHIS_PACKAGE_DLL_DIR`, the hub's `kataglyphis_install_package_dlls`,
  with `Copy-PeImportClosure` over the engine's exe and DLL, searching the hub's
  `Get-ProductDllSearchPath` (the chain ONNX Runtime, `C:\runtime\bin`, the
  target's VC++ runtime), so every CPack installer carries it. The portable
  bundle and the MSIX, which ships the bundle's `bin\` whole, are built on both
  arches into `dist/windows-<x64|arm64>`. The x64 MSIX moved from `dist/msix` to
  `dist/windows-x64/msix`, and `windows-x64.yml` uploads `dist/windows-x64` as
  `AccelerANTgine-windows-x64`. Needs the hub at the commit that adds
  `Get-ProductDllSearchPath`; an older pin stops with that commit named.
- 2026-09-24 — **workflows follow the owner's fleet naming convention**
  (kebab-case files, one file per platform + arch, display names
  `<Platform> <Arch> · <what>`). Renamed: `linux_run.yml` →
  `reusable-linux.yml` ("Linux · reusable build"), `linux_run_x86.yml` →
  `linux-x64.yml` ("Linux x64 · build + test"), `linux_run_arm.yml` →
  `linux-arm64.yml` ("Linux arm64 · build + test"), `windows_run.yml` →
  `windows-x64.yml` ("Windows x64 · build + test"); `lint-gates.yml` and
  `submodule-pins.yml` keep their files and now display as "Lint gates" and
  "Submodule pins". Triggers are unchanged — all three platform lanes still run
  on every push and PR to `main`/`develop`. The README badges, AGENTS.md, the
  Sphinx overview and every comment naming a workflow file moved with them;
  the entries below keep the names they had at the time. Touching the files
  also cleared all ten of this repo's hub workflow-convention findings: the two
  runner-owning `build` jobs carry `timeout-minutes` (120 Linux, 240 Windows,
  against measured green runs of at most 48 and 78 minutes), every renamed
  workflow declares `permissions:` (`contents: read` + `packages: read`, the
  repository's restricted default, so the token can do nothing it could not
  before), and both uploads set `if-no-files-found: error`.
- 2026-09-23 — **ONNX Runtime is REQUIRED and chain-only** (ANTfrastructure
  owner rule of 2026-09-23). `cmake/SystemLibDependencies.cmake` searches one
  prefix — `-DONNXRUNTIME_ROOT`, else `$ENV{ONNX_ROOT}` (Windows image) or
  `/usr/local/lib/onnxruntime-cpu` (Linux image) — with `NO_DEFAULT_PATH`, and
  configure stops with `FATAL_ERROR` when it is missing or when its runtime
  library does not embed the chain's ORT source root (`C:\temp\onnx-src\…`,
  `/opt/onnxruntime/…`). Gone: the `C:/onnxruntime`, `C:/onnx`, Program Files,
  vcpkg, `/opt/onnxruntime`, `/usr`, `/usr/local` and pkg-config fallbacks, the
  `ONNX_LIB`/`ONNX_INCLUDE` and `$ENV{ONNXRUNTIME_ROOT}` shortcuts, and the
  WARNING that told users to download a release or `apt install
  libonnxruntime-dev`. Also fixed: on Linux the search list used to be
  overwritten after the override was inserted, so `ONNXRUNTIME_ROOT` never
  applied there. A build without ORT (`HAS_ONNXRUNTIME=0`) is no longer
  reachable through a missing library. The CUDA EP code is unchanged.
  The shipped ORT is proved as well: `scripts/windows/Build-Windows.ps1` runs
  ANTfrastructure's G6 census (`Test-OrtProvenanceTree`) over each `bin\` after
  `Copy-MediaRuntimeBundle`, and `Build-PythonBindings.ps1` copies only the chain
  layout (`Get-OnnxChainLayout`; it used to copy every `onnxruntime*.dll` under
  `ONNX_ROOT`, NuGet trees included) and proves the package with G6 before it
  reports it staged. The CPack installers carry it as well: the NSIS, WiX and
  ZIP packages were built from `install()` rules that held no ORT, so an
  installed exe loaded System32's Windows ML copy. `SystemLibDependencies.cmake`
  now installs the proven `onnxruntime.dll` (+ `onnxruntime_providers_shared.dll`,
  `DirectML.dll`) into `bin\`, and the release step runs G6 over a
  `cmake --install` of the tree before `--target package`. Both scripts need the
  hub pin at its ORT single-source commit of 2026-09-23 or later and stop
  naming it otherwise: at the older pin the lane
  staged NuGet layouts only and the exe loaded System32's `onnxruntime.dll`.
- 2026-09-14 — `scripts/linux/run-static-analysis-format.sh` runs every analysis
  through ANTfrastructure's `01-core/gates.sh` and `require_tools`: no `|| true`
  and no warn-and-skip survive, so a missing tool is red rather than green.
- 2026-09-15 — `scripts/windows/Build-Windows.ps1` drives the hub's
  `Invoke-CmakeConfigureAndBuild`, `Invoke-CtestDiscoveredTests`,
  `Invoke-ClangTidyFixStep`, `Invoke-ClangFormatStep` and `Invoke-ToolchainChecks`
  instead of hand-rolled equivalents; its build-directory/preset table moved to
  `scripts/windows/Build-Windows.config.psd1`.
- 2026-09-15 — `scripts/linux/ci-release.sh` configures and builds through
  ANTfrastructure's `linux/scripts/lib/cmake-build.sh` and `lib/app-packaging.sh`;
  its hard-coded Flatpak runtime branch is gone in favour of the hub pin in
  `versions.env`. `ci-docs.sh` calls `docs_build_main` rather than
  re-implementing its step order.
- 2026-09-15 — `scripts/linux/ci-finalize.sh` no longer swallows a failed
  `chown`. It fixes only the paths whose ownership actually differs, is fatal
  when it fails as root, and explains itself when an unprivileged uid simply
  cannot hand a file to another owner.
- 2026-09-15 — `.gitignore` fences `*.onnx` and `*.bmp` with `models/yolo26n.onnx`
  and `images/Engine_logo.bmp` re-included: the two tracked binaries stay, no
  history is rewritten, and a third one cannot arrive unnoticed.
- 2026-09-15 — the three Windows wrappers that never launch the application were
  renamed to say so: `Start-Build.ps1` → `Invoke-ContainerBuild.ps1`,
  `Start-PythonBindings.ps1` → `Invoke-ContainerPythonBindings.ps1`,
  `Start-Help.ps1` → `Show-BuildHelp.ps1`.
- 2026-09-15 — `third_party/ANTfrastructure` moved to `35960a87` and four
  helpers this repo had written locally, each under a header saying it would
  leave once the hub grew one, came from the hub instead.
  `scripts/linux/ci-release.sh` configures through a single `cmake_build_main`
  using the new repeatable `--configure-arg` — the hand-written
  `cmake -B … --preset` carrying `-DCMAKE_LINK_WHAT_YOU_USE` and
  `-DCPACK_ENABLE_APPIMAGE` is gone — and packages through
  `app_packaging_ensure_flatpak_runtime` and
  `app_packaging_package_cmake_install_flatpak`, which stage container-native
  (so a bind-mounted workspace cannot refuse the `fchmod` that
  `flatpak build-bundle` performs) and let `ostree` rather than
  flatpak-builder's exit code decide whether the app was committed.
  `scripts/linux/ci-finalize.sh` calls `01-core/bind-mount-ownership.sh`.
  `scripts/windows/Build-Windows.ps1` stages its media runtime through
  `WindowsMediaRuntime.Common`, whose recursive NuGet probe follows the target
  runtime identifier instead of a literal `win-x64`; this lane's presets are all
  `x64-*`, so it resolves to the same `win-x64` it always matched.
- 2026-09-15 — `third_party/ANTfrastructure` moved to `d339cd52`, whose
  `app_packaging_require_flatpak_tools` requires `ostree` alongside `flatpak` and
  `flatpak-builder`, reports every missing tool rather than only the first, and
  names what the packaging step wanted each one for. That is the measurement this
  repo made earlier the same day — the packagers' verdict is an `ostree refs`
  query and Debian's `flatpak` depends on libostree rather than on the CLI, so a
  dev box without it reported "not committed" over an export that had succeeded
  — so the `has_tool ostree` branch `ensure_flatpak_tools` had grown is gone
  again. The function keeps its apt/`AUTO_INSTALL_FLATPAK` half, `ostree` among
  the packages it installs included: that knob serves a dev box the hub's
  container helper does not.

### Removed

- 2026-09-14 — generated output left the index: `docs/_build_validation/`,
  `docs/test-results*/`, `docs/test_results.xml` and `profile.prof`.
- 2026-09-15 — `Test/python/__pycache__/*.pyc` left the index; `__pycache__/` is
  now ignored.
- 2026-09-15 — 254 lines of local helper code, replaced by the hub rather than
  deleted: `ensure_flatpak_runtime` (32), `build_flatpak` (69) and
  `normalize_installed_file` (17) from `scripts/linux/ci-release.sh`;
  `fix_bind_mount_ownership` (45) from `scripts/linux/ci-finalize.sh`; and
  `Add-ExistingDirectory` (13), `Get-RuntimeDependencyDirectories` (45) and
  `Copy-RuntimeDependencies` (33) from `scripts/windows/Build-Windows.ps1`.
  `load_project_metadata` and `ensure_flatpak_tools` stayed: nothing upstream
  reads `CMakeCache.txt`, and the apt/`AUTO_INSTALL_FLATPAK` knob is for a dev
  box the hub's container helper does not serve.
- 2026-09-29 — **the injected `--gcc-toolchain` and the compiler-LLVM-tools
  lookup, both retired by the image** (hub BACKLOG CON37). `:latest` of
  2026-09-29 (index `sha256:696642b2…`) lets a bare `clang`/`clang++` select
  `/opt/gcc-16.2.0` through `<native-triple>-clang{,++}.cfg` (hub CON16) and
  puts clang's own LLVM 23 `clang-tidy`/`llvm-profdata`/`llvm-cov` on PATH
  (CON15). Gone: `MYPROJECT_GCC_TOOLCHAIN_PATH` and its `--gcc-toolchain`/
  `-L`/`-rpath` block in `CMakeLists.txt`, the same flag in `Src/CMakeLists.txt`'s
  corrosion `CXXFLAGS` (cxx's `cc` build passes `--target=<native triple>`,
  which loads the same cfg), `ci-run-all.sh`'s `export_clang_gcc_toolchain_env`
  call, and `ci-common.sh`'s `compiler_llvm_tool`/`use_compiler_llvm_tools`
  with their callers in `ci-coverage.sh` and `run-static-analysis-format.sh`.
  `clang-format` stays 21. Measured in the published amd64 child
  (`sha256:e1bc35af…`), CI's clang arguments: no `--gcc-toolchain` on any
  command line, ctest 6/6 and 4/4, 10 profiles merged, cmake-format,
  clang-format, scan-build and clang-tidy (18 files) ok, and tar.gz, deb,
  AppImage and flatpak built. The x64 gcc job's link failure
  (`R_X86_64_TPOFF32` against nlohmann's `nesting_depth` in
  `config_loader.cpp.o`) is older than this change and unchanged by it. The
  AGENTS.md pitfall about arm64's missing libsanitizer went too: run
  36568033223 was green on this image.

### Fixed

- 2026-10-16 — **The arm64 profile workload no longer segfaults now and then.** The clang leg of
  `linux-arm64.yml` failed in `ci-profile-bench.sh` with exit 139 about 0.2 s into the CLI's
  WebRTC workload (run 38842056562), on the same image and code as a green run the day before.
  Reproduced on a Pi 5 in the same image: only with `CPUPROFILE` set, and only with gperftools'
  default `libgcc` stack walker, which unwinds from inside its SIGPROF handler (6 crashes in 140
  starts at 4 kHz, one in 82 at CI's 100 Hz, 0 in 80 without the profiler). `generic_fp` crashed in none of 210 starts and
  gave a mean stack depth of 17.3 against 15.7, so the script sets it on arm64, unless
  `TCMALLOC_STACKTRACE_METHOD` is set already. The README also stops saying the CI image has no
  `libprofiler`: it has carried one, and every profile run has used it.

- 2026-10-12 — **The cmake-format gate fails on drift instead of rewriting it.**
  `run-static-analysis-format.sh` ran the hub's cmake-format in place, so every CI run reformatted
  its own checkout and passed. `Bindings/python/CMakeLists.txt` had drifted that way since b44a1a8
  (a one-line `nanobind_add_module`). The gate now passes `--check`, and that file is formatted. In
  `:latest` the script exits 0 on this tree and 1 with one planted deviation.

- 2026-10-11 — **The Windows arm64 lane starts again.** Hub eb7a05bb dropped `bundle-artifact-name`
  and the bundle-gate job from `container-ci-windows.yml`, because the hub now gates its `:winarm64`
  bundle in its own `windows-arm64.yml`. This lane still passed the input, so GitHub refused the
  workflow before any job ran (`startup_failure`, run 38174233712). The input is gone. The build,
  the arch gate and the device run are unchanged.

- 2026-10-11 — **The docs build no longer reads `Test/python/onnx_models.py`.** Breathe parsed its
  `list[int]` annotations as C++ and failed the warnings-as-errors Sphinx build on Linux x64 (run 38142935942);
  `EXCLUDE_PATTERNS` in `Doxyfile.in` drops that helper, the binding and threading tests stay documented.

- 2026-10-11 — **`OnnxInferenceEngine` and `YoloDetector` survive concurrent calls.**
  `initialize` reset the session while a `run_inference` that had released the GIL was still
  using it. That was a use-after-free on the GIL build as well: `test_threading.py` segfaulted
  in `test_reinitialize_while_other_threads_run` on the cp314 wheel. Both classes now hold a
  `std::shared_mutex`: runs, getters and `is_initialized` share it, since ORT's `Run` is
  thread-safe, and `initialize` takes it alone. `YoloDetector::initialize` also clears
  `initialized` first, so a failed re-initialisation no longer reports a ready detector. In the
  bindings:
  - every `def_rw` field and `BoundingBox.__repr__` take `nb::lock_self()`;
  - both `initialize` methods copy their config under the argument's lock, then release the GIL;
  - `run_inference_multi_input` iterates a copy of its dict.

  On the pre-fix sources with the 3.14t wheel, the config, re-initialise and detect tests failed
  or crashed in 3 of 3 runs each. With the fix, both wheels passed 10 of 10 runs.

- 2026-10-01 — Found by the new tests, each with one that fails without the fix:
  - `OnnxInferenceEngine` called the ONNX Runtime C++ wrapper under `ORT_NO_EXCEPTIONS`, so a
    missing or corrupt model, a wrong input name or shape, or a CUDA request on a CPU build
    `abort()`ed the process. It goes through the C API now and returns `ModelLoadFailed`,
    `InferenceFailed` or `SessionCreationFailed`; a failed `initialize` leaves no half session.
  - `GStreamerPipeline::create_pipeline` never looked up the `appsink` or `appsrc`, so
    `pull_sample`, `push_buffer` and the buffer callback did nothing for a pipeline built from
    a description; that includes every `VideoDetectorPipeline`. Frame metadata read width and
    height with `gst_structure_get_uint`, which never matches raw-video caps (`G_TYPE_INT`),
    so every frame said 0x0. The `new-sample` handler returned `void` where appsink reads a
    `GstFlowReturn`. appsink and appsrc are now driven through the C API
    (`gst_app_sink_set_callbacks`, `gst_app_sink_pull_sample`, `gst_app_src_push_buffer`): on
    Windows the `new-sample`, `pull-sample` and `push-buffer` signals delivered nothing while
    `gst_app_sink_try_pull_sample` worked (run 36902874261). The parsed pipeline's floating
    reference is sunk, a partly parsed pipeline is released, and the element references are
    dropped.
  - `VideoDetectorPipeline`'s frame callback captured `this`, which the factories leave
    behind when they return the pipeline by move; it captures the Impl. The Impl also
    destroyed its callbacks before stopping the stream that calls them (found by TSan).
  - On clang-cl the fuzz suite crashed before `main` with an ASan access violation in absl's
    flag registry: absl's swisstable layout follows ASan, which clang-cl applies through
    `myproject_options` only, so the instrumented suite and the uninstrumented absl disagreed.
    The suite is built with `-fno-sanitize=address,undefined` there, like absl.
  - `parse_webrtc_config` wrapped unsigned values above 2^32-1 instead of rejecting them.
  - YOLO decoding indexed an empty output shape, read class scores from the next row when a
    row was shorter than `num_classes`, and let NaN or infinite values become boxes, which
    then broke `std::sort`'s ordering in NMS.
  - On Windows every suite registered through the hub's `add_test` fallback ran with
    `PATH=<exe dir>` only: its `ENVIRONMENT "PATH=a;b;..."` is a CMake list that ctest splits
    at the semicolons. `kataglyphis_configure_gtest_discovery` puts `bin\` back through
    `ENVIRONMENT_MODIFICATION`, and the Profile benchmarks run with `bin\` on `PATH`; both
    died with `0xc0000135` once the suites imported `AccelerANTgine.dll`. On the runner host
    the loader then took Windows ML's `onnxruntime.dll` 1.17 from System32, ahead of `PATH`;
    the Debug and Profile build roots get the chain ORT beside the suites.
  - `WebRTCStreamer::initialize` called `gst_deinit()` when no WebRTC element exists, which
    no later `gst_init` can undo; `stop()` sent an EOS to a pipeline that never started (a
    leaked event and a one-second wait) and leaked the EOS message; the bus watch and its
    handlers outlived the streamer.

- 2026-09-30 — **The Linux x64 gcc job links again; both module targets are
  PIC.** Red since the NLOHMANN_JSON bump of bd3fb23 (2026-09-28), which added
  `basic_json::nesting_depth()` and its function-local `static thread_local`.
  `nlohmann_json_modules` and `tomlplusplus_modules` are static libraries that
  were compiled without `-fPIC`, and GCC 16.2.0 writes the TLS model of a
  template instantiated inside the module (`basic_json<>`, through `using json`)
  into the CMI: `json.cppm` picked local-exec, and `config_loader.cpp`, compiled
  with `-fPIC`, took that model from the CMI instead of choosing its own, so
  `libAccelerANTgine.so` died with `R_X86_64_TPOFF32 … local-exec is
  incompatible with -shared`. A two-file reproducer shows it without CMake: the
  importer's object carries `R_X86_64_TPOFF32` when the interface was built
  without `-fPIC` and a PIC-safe access when it was built with it. aarch64 was
  never fixed, only quiet: the same importer gets `R_AARCH64_TLSLE_*`, which
  ld.bfd accepts in a shared object, so the green arm64 gcc job linked a TLS
  access that assumes the executable's TLS block. clang decides the model in the
  importer and was never affected. `POSITION_INDEPENDENT_CODE ON` on both
  targets (`third_party/CMakeLists.txt`) is the fix, not a workaround: their
  objects are linked into a shared library, and a BMI must be built with the
  importer's code model like it must with its `-pthread`. No existing GCC bug
  covers the CMI not recording `-fPIC`.
- 2026-09-25 — **README, AGENTS.md and the Sphinx pages match the tree again.**
  What a reader would have hit: the README said to run
  `cmake --build --preset <name> .` from inside `build/`, which the image's
  CMake 4.4.3 refuses with `Unknown argument .`; its Windows example passed an
  absolute `-LogDir`, which `Build-Windows.ps1` joins onto the workspace;
  AGENTS.md put `knt_push_frame` in this repo's C API, which holds only
  `kataglyphis_add` (the plugin exports `knt_push_frame` itself).
  Also corrected: the Renovate notes (the default is every manager the tree has,
  and `--apply` rewrites manifests and locks too, since hub a0254781), `.clang-tidy`
  listed as a shared config (`.antfrastructure-shared.manifest` keeps it local),
  `Build-PythonBindings.ps1` said to run tests it does not run, and the Windows
  CI page, which still described the lane before `container-ci-windows.yml`.
- 2026-09-24 — **the docs step renders the test results itself, and for the first
  time.** Run 36052807549 passed build and tests, then died in `ci-docs.sh` at
  `Installing pandoc via apt` → `This script requires sudo or root`. The image has
  no pandoc and the lane runs as uid 1001. The pandoc block had always been there,
  but every earlier run failed in Sphinx before reaching it. Nothing had ever needed
  it either: `ctest --output-junit` writes `docs/test_results*.xml` (underscore),
  and the step globbed `test-results*.xml`/`test-*.xml`, so it converted nothing
  (`converted=0`). `scripts/linux/junit_to_markdown.py` (stdlib only) now turns
  each report into a Markdown page in `docs/source/test-results/`. That means one
  H1 page, a table per suite and the failed tests' output, with no raw HTML, so
  Sphinx `-W` reads it. It replaces junit2html (dropped from `requirements.txt`)
  and pandoc. The step reads exactly the files the test step writes, and it
  deletes stale generated pages before rendering. The site no longer copies
  `docs/test-results/`, which nothing writes now. `conf.py` listed
  `docs/source/test-results` in `html_extra_path`, and the HTML builder drops
  those directories from its sources, so the pages were never built at all (only
  linkcheck read them). They are real pages now. The index reaches them through a
  checked `:doc:` link instead of the `<test-results/>` URL, which only junit2html's
  copied output ever filled. Checked by running `ci-docs.sh` in the image on a copy
  of the tracked tree with this tree's two reports: html and linkcheck
  `build succeeded` under `-W`, and `test-results/test_results.html` has the six
  rows.
- 2026-09-24 — **every configuration's `bin\` carries the image's GStreamer core
  DLLs.** The first run with the import-closure report (36044940426) named the cause
  right away. The CLI was missing `gstreamer-1.0-0.dll`, `glib-2.0-0.dll`,
  `gobject-2.0-0.dll`, `gstapp-1.0-0.dll` and `gstanalytics-1.0-0.dll`, all
  imported by `AccelerANTgine.dll`. The VC++ runtime (14.51) and the ASan runtime
  already resolved from `bin\`. The hub's `Copy-MediaRuntimeBundle` looks for
  GStreamer only where its SDK installer puts it, and the image builds it into
  `C:\runtime\bin`, so it had staged only the 7 ONNX Runtime DLLs.
  `Copy-ImageGStreamerRuntime` copies that directory's DLLs (`GSTREAMER_BIN`
  overrides the path) with the same exclusion OmniAccelerANT's runner bundling
  uses: never an ORT-family DLL. It runs before each `Assert-BundleChainOrt`, so G6
  proves the final directory. The MSIX payload lists its files by name and does not
  change.
- 2026-09-24 — **the docs build renders the test-result pages before Sphinx reads
  them.** The Linux x64 lane (run 36035276548) failed `make linkcheck` on a single
  warning, made fatal by `-W`: `test-results/index.rst:9: toctree glob pattern '*'
  didn't match any documents`. `ci-docs.sh` copied `docs/test-results-md` into the
  Sphinx source before `docs_build_main`, but produced it after, so a fresh checkout
  built an empty toctree. A local rerun hid this by picking up the previous run's
  pages. The script now calls the library's four steps one by one and renders the
  pages between the venv (which installs junit2html) and Sphinx. A build with no
  JUnit XML at all gets a `no-results.md` page that says so, instead of an empty
  glob. Checked: shellcheck-warnings ratchet OK (7 frozen, none new), and the copy
  logic both ways (placeholder when empty; pages copied, stale placeholder removed).
- 2026-09-24 — **the host runs get the VC++ runtime of the toolset that built them, and
  say what is missing when a binary will not start.** With clang-tidy and the ASan helper
  fixed, run 36035275991 built everything and reached the host steps. The Debug suites
  passed there, but the CLI would not start ("Windows loader/runtime mismatch"). The suites
  are placeholders that never call the library, so the CLI is the first binary on the
  runner to load the real closure. The binaries come from the image's VS 2026 toolset
  (14.51), while the windows-2025 runner carries the VS 2022 redistributable, which is
  older and only backward-compatible. `Build-Windows.ps1` now copies the toolset's own CRT
  DLLs (`VCToolsRedistDir\x64\Microsoft.VC*.CRT`) beside every configuration's `bin\` and
  build root: Microsoft's supported app-local deployment, and build-tree only, since the
  installers pack the CMake install tree and MSIX names its files. When a binary still will
  not start, `Start-Windows.ps1` walks its import closure in the loader's order (exe dir,
  System32, PATH). It names every DLL it cannot find and the version each runtime DLL
  resolves to, so the next failure names its cause rather than the hub's single message
  for two exit codes. Both were checked on this host: the staging copies into both
  directories and warns without a redist; the report named `python314.dll` as missing for a
  lone `python.exe`.
- 2026-09-24 — **the Windows clang-tidy step skips every TU that reads a BMI**
  when no clang-tidy sits beside the compiler. With the MSVC runtime fixed (next
  entry), run 36008508666 built all 607 steps, then failed its first clang-tidy
  file: `config_loader.cpp: module file '…kataglyphis.config_loader.pcm' built
  from a different branch () than the compiler`. The image compiles with its
  patched LLVM, which ships no clang-tidy, so the step ran scoop's. The hub's
  default skip only matches `import kataglyphis`, which misses implementation
  units, `import nlohmann.json;` and `import tomlplusplus;`. The step now uses
  the compiler's own `clang-tidy.exe` when there is one (read from
  `CMAKE_CXX_COMPILER`), and otherwise skips the implementation units and every
  import, which leaves the six self-contained `.ixx` interfaces. This has been
  broken since the image switched compilers; weeks of earlier failures in the
  same lane hid it. AGENTS.md § 4 has the Windows half of "Every LLVM tool that
  reads clang's output must be the compiler's own".
- 2026-09-24 — one MSVC runtime for the whole build. abseil 20260526.0 sets
  `CMAKE_MSVC_RUNTIME_LIBRARY` to `MultiThreaded$<$<CONFIG:Debug>:Debug>DLL` in its
  own scope (its `CMakeLists.txt:64-67`), so under the clang-cl ASAN Debug preset,
  where `ProjectOptions` forces `MultiThreadedDLL`, every absl object carried MDd
  while the rest carried MD. The Windows lane compiled 550 of 607 steps and then
  died linking FUZZTEST's `grammar_domain_code_generator`: `lld-link:
  /failifmismatch: mismatch detected for 'RuntimeLibrary'` (MD_DynamicRelease vs
  `absl_flags_parse.lib` MDd_DynamicDebug). It stayed hidden behind the image's
  sccache endpoint, which failed every compile first. `cmake/MsvcRuntime.cmake`
  now pins every compiled third-party target to the project's runtime (end of
  `third_party/CMakeLists.txt`), and the root `CMakeLists.txt` fails the configure,
  naming the targets, if anything in this tree would still link another runtime.
  The check walks this project's tree only: embedded in a Flutter runner (the
  OmniAccelerANT plugin `add_subdirectory()`s it), the runner's targets are not
  judged. Proven on the real abseil 20260526.0 source: without the pin the check
  names `absl_base`, `absl_flags_parse`, … (MultiThreadedDebugDLL); with it, all
  93 compiled targets resolve to MultiThreadedDLL. Release builds, where
  `ProjectOptions` sets no runtime, are untouched.
- 2026-09-12 — the CI image reference is resolved from ANTfrastructure's
  `versions.env` instead of being retyped here.
- 2026-09-23 — **the clang lanes' coverage step measures again** (x64 and arm64,
  runs 35921977662 / 35921977310 stopped at `error: Test/compile/default.profraw:
  No such file or directory`). Three causes, each fixed here:
  `myproject_ENABLE_COVERAGE` has defaulted OFF since 2ace55e and
  `linux-debug-clang` never set it, so nothing was instrumented — the preset now
  sets it ON (`linux-debug-clang-tsan` does not inherit it and stays
  uninstrumented); `gtest_discover_tests` runs each test case as its own
  process, so one fixed `default.profraw` could hold at most the last one —
  `ci-build-and-test.sh` now sets `LLVM_PROFILE_FILE=<build>/profraw/%p.profraw`
  (emptied first) for the ctest and fuzz runs, and `ci-coverage.sh` merges every
  file there (new `--profraw-dir`, passed to both by `ci-run-all.sh`); and the
  image's PATH `llvm-profdata` is Ubuntu's LLVM 21, which refuses clang 23's raw
  profile format 11 — `ci-coverage.sh` now puts the compiler's own tools
  (`clang++ -print-prog-name=llvm-profdata`) first. The report's object is now
  `lib/libAccelerANTgine.so`, where `Src/` is compiled; `./compileTestSuite`'s
  own mapping held only `Test/`, which the ignore regex drops. Measured in the
  `latest-cross` image at `/workspace`: 10 profiles (6 test cases, 3 discovery
  runs, 1 fuzz run), the TSan tree with 0 instrumented build lines, and a report
  over the ten `Src/` files at 0.00% — the suites never call the library.
- 2026-09-23 — **`ci-profile-bench.sh` no longer dies with exit 127 where perf
  cannot run.** The gcc-x64 job of run 35921977662 got as far as `timeout:
  failed to execute process: No such file or directory` / `perf record failed
  with exit code 127`: the image has no `perf` (Ubuntu 26.04's
  `linux-tools-common` stopped shipping `/usr/bin/perf`; it is `linux-perf`
  now). A probe (`perf record` with the real options around `true`) now decides:
  where it fails, the lane WARNs with perf's own message and skips the recording
  (and, until the 2026-09-24 entry below, the workload with it); the benchmark
  suite runs either way. Where it passes, everything but the window-closing exit
  124 is still fatal, as since f98abe0. README no longer claims the CI image
  carries perf and gperftools.
- 2026-09-24 — **a working `perf` records the whole window now; the 09-23 fix
  alone was not enough.** With `linux-perf` installed in a `--privileged`
  `latest-cross` container (how CI runs), the probe passed and the lane died
  `profiled workload exited cleanly before the 20s window closed`: the workload,
  `bin/AccelerANTgine --webrtc --source test`, is a WebRTC producer, and with no
  signalling server on its default `ws://127.0.0.1:8443` it logs `Connection
  refused`, breaks out on `StreamState::Error` (`Src/cli_main.cpp:250-258`) and
  returns 0 about 200 ms in. `ci-profile-bench.sh` now starts the image's
  `gst-webrtc-signalling-server` on `127.0.0.1:18443` (new `--signalling-port`)
  for the window, passes the CLI `--server=` to it, and stops it afterwards, on
  the failure paths too; a `--profile-args` that names its own `--server` gets
  no server. Where perf cannot run, the workload still runs for a
  `--smoke-seconds` window (10 s) without a recorder, so an early exit is red
  there as well — skipping it is what hid this in CI. Measured in the
  `latest-cross` image with `linux-perf` installed: the clang lane at CI's 180 s
  window recorded 1558 samples (12.6 MB `perf.data`), the gcc lane at 20 s 229,
  both closing on exit 124 with the benchmark suite after them; without perf
  the 10 s window closes the same way after `State: Connecting -> Streaming`,
  and no signalling server outlives a run.
- 2026-09-24 — **clang-tidy is the compiler's own, like the coverage tools.**
  Once coverage passed, the clang lane's next step failed in the image (CI never
  got that far): bare `clang-tidy` is Ubuntu's LLVM 21 and cannot read the
  module PCMs clang 23 writes (`module file … uses a newer format that cannot be
  read`, all 18 `Src/` files, `== clang-tidy: FAILED (exit 1) ==`). The
  `-print-prog-name` lookup moved from
  `ci-coverage.sh` into `ci-common.sh` (`compiler_llvm_tool`,
  `use_compiler_llvm_tools`); `ci-coverage.sh` uses it for `llvm-profdata` and
  `llvm-cov`, and `run-static-analysis-format.sh` for `clang-tidy` alone, in a
  subshell, so `clang-format` keeps the version its verdict was made with.
  Measured in the `latest-cross` image, the clang lane in `ci-run-all.sh` order:
  build + ctest, coverage (10 profiles merged) and all four static gates
  (cmake-format, clang-format, scan-build, clang-tidy from
  `/usr/local/llvm-target/bin`) exit 0. The ARM workflow stays red regardless:
  its gcc job dies compiling on `sanitizer/common_interface_defs.h`, because the
  image's native aarch64 GCC ships no libsanitizer — an image fix, AGENTS.md § 4.

## Historical measurements

Kept because they date a claim that is no longer true, which is the only reason
a measurement belongs in a changelog rather than in `AGENTS.md`.

- **2026-09-09, Renovate `--apply`.** At that date exactly one of the seven
  `.gitmodules` entries declared a `branch =` (`third_party/ANTfrastructure`,
  `branch = main`). `--apply --dry-run` found five behind (`FUZZTEST`,
  `GOOGLE_BENCHMARK`, `NLOHMANN_JSON`, `SPDLOG`, `nanobind`), printed all five
  as **REFUSED** because they named no branch, and ended in "nothing to apply"
  with `git status` unchanged. That refusal was the feature: an unset branch does
  not disarm `git submodule update --remote`, it makes it walk to the remote's
  *default* branch. Since ff4e867 all seven declare a branch, so `--apply` now
  moves every one that is behind.
- **2026-09-09, the report-only managers.** `pep621`, `pip_requirements`,
  `cargo` and `pre-commit` together returned two rows, both from
  `Src/rusty_code/Cargo.toml` and both printing `1.0 → 1.0`: the report shows the
  *manifest* value and the range already covered the new release (the JSON behind
  it said 1.0.194 → 1.0.200, updateType patch — a lock move). The same run warned
  `Rate limit exceeded for api.github.com`; the variable that clears that under
  `--platform=local` is `GITHUB_COM_TOKEN`, not `RENOVATE_TOKEN`.

<!-- Links -->
[Unreleased]: https://github.com/Kataglyphis/AccelerANTgine/compare/v0.0.4...HEAD
[0.0.4]: https://github.com/Kataglyphis/AccelerANTgine/compare/v0.0.3...v0.0.4
[0.0.3]: https://github.com/Kataglyphis/AccelerANTgine/compare/v0.0.2...v0.0.3
[0.0.2]: https://github.com/Kataglyphis/AccelerANTgine/compare/v0.0.1...v0.0.2
[0.0.1]: https://github.com/Kataglyphis/AccelerANTgine/releases/tag/v0.0.1
