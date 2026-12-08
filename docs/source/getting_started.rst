Getting Started
===============

Prerequisites
-------------

- **C++23** or higher and **C17** or higher; optional: the newest clang, installed
  via apt (see `apt.llvm.org <https://apt.llvm.org/>`_)
- CMake 3.31.6 or newer
- Optional: ANTfrastructure's
  ``third_party/ANTfrastructure/linux/scripts/02-toolchain/setup-dependencies.sh`` prepares
  important dev tools; this repo carries no local copy
- Git submodules checked out
- ONNX Runtime from the family image's chain build: configure searches only
  ``-DONNXRUNTIME_ROOT``, else the image's own prefix, and stops without it
- GStreamer 1.24 or newer, found through pkg-config
- Rust (cargo): the crate is part of every build
- Python tooling, for a local Sphinx build
- Docker, for the Windows container build

Install From A Release
----------------------

Linux packages start outside the build image since v0.0.2. Every
`release <https://github.com/Kataglyphis/AccelerANTgine/releases/latest>`_
carries a ``.deb``, a tarball and an AppImage for x86_64 and aarch64, the Windows
installers for x64 and arm64 (setup ``.exe``, MSI, MSIX and zip; arm64's setup
``.exe`` since v0.0.3), and a ``SHA256SUMS``. The Linux packages bring the C++
runtime, ONNX Runtime and the C library they were built against. Up to v0.0.3
only GStreamer comes from the distribution, and the ``.deb`` asks for 1.26 or
newer: Debian 13 (tested on a Raspberry Pi 5) and Ubuntu 26.04 have it, Ubuntu
24.04's 1.24 is too old. After v0.0.3 the packages carry the image's own
GStreamer and its plugins too (owner, 2026-10-17), and the ``.deb`` depends on
glibc and EGL alone (``CHANGELOG.md``, *Unreleased*).
Packaged Linux launchers clear inherited GStreamer plugin, scanner and registry
settings so the shipped plugins load, and the shipped ``gst-plugin-scanner`` writes the registry;
library embedders retain their own settings.
The host GPU SDK library path is still available to GPU packages.

.. code-block:: sh

   sha256sum --check --ignore-missing SHA256SUMS
   sudo apt install ./AccelerANTgine-*-Linux-$(uname -m)-*.deb   # or: unpack the tarball, run usr/bin/AccelerANTgine
   AccelerANTgine --version

Every package carries the project license and the list of its third-party components with their
license texts: :doc:`third_party_licenses`.

Windows GPU builds stage the image's GStreamer plugins, its plugin scanner and their runtime
dependencies in the package. The standalone Windows executables clear inherited plugin, scanner and registry
settings when the bundled plugin directory is present; library embedders retain their settings.
``AccelerANTgine --gst_check`` verifies the required elements, their origin and a working scanner;
on Windows it treats the Linux-only camera sources as optional. The cached Windows images
inspected during development lack ``vp8enc``, so the check still fails until the image supplies
it. The install-time license gate also blocks the new plugin closure until the image supplies
verifiable dependency provenance and license texts (ANTfrastructure backlog CON183-CON185).
Existing Windows CPU packages do not yet stage this plugin set, so their clean-host media
capabilities still depend on the locally available GStreamer installation.

ONNX execution providers
------------------------

The library API defaults to CPU. Embedders can choose ``ExecutionProvider::Cuda`` for NVIDIA,
``ExecutionProvider::MigraphX`` for AMD on Linux, ``ExecutionProvider::DirectML`` for a
DirectX 12 GPU on Windows, or the CPU providers ``ExecutionProvider::Xnnpack`` and
``ExecutionProvider::Dnnl`` in either ``SessionConfig`` or ``YoloConfig``. The Python bindings
expose these values as ``ExecutionProvider``, the one enum the detector and the text generator share,
with ``execution_provider`` and ``device_id`` fields.
For the locked DEIM model, Python callers must also set ``YoloConfig.output_layout`` to
``YoloOutputLayout.CornersScoreClass`` or ``Auto``; the default ``CenterObjectnessScores`` is for YOLOv5 rows.
The existing ``enable_cuda`` field remains supported. A conflicting provider and CUDA request or a
negative device ID fails initialization with ``SessionCreationFailed``. A provider the loaded ONNX
Runtime was not built with, or one it lists but cannot load, fails with ``ProviderUnavailable``
and ``OnnxInferenceEngine::provider_error()`` holds ONNX Runtime's reason; ``provider_available()``
asks the runtime first. MIGraphX is a plugin module that the runtime never lists: for it
``provider_available()`` says whether ``libmigraphx-ep.so`` is on disk, and a missing module, a failed
registration or a device the plugin does not offer is ``ProviderUnavailable`` as well (see below).
The chain ONNX Runtime in ``:latest`` builds XNNPACK on every architecture,
so ``xnnpack`` runs on amd64 and arm64. It lists DNNL on amd64 only, and the image ships no
``libdnnl.so.3``, so ``dnnl`` is ``ProviderUnavailable`` on both (``BACKLOG.md``, hub CON191).
A process that finds ``libonnxruntime.so.1`` through ``/opt/opencv5/lib`` cannot load any
provider library either: ONNX Runtime looks for them beside the path it was loaded from.

``SessionConfig::intra_op_num_threads`` (``YoloConfig`` too) sets ONNX Runtime's intra-op thread
count, and XNNPACK's own pool gets the same number. The ``[model]`` table's ``intra_op_threads``
key sets it from ``resources/configs/inference_config.toml`` (0 or absent keeps 4), and the demo's
``--threads <n>`` overrides both. ``applied_intra_op_num_threads()`` reports what the session
options received. ONNX Runtime may still run
unsupported model operations on its CPU provider. DirectML sessions use sequential execution,
disable memory patterns and serialize inference calls as required by ONNX Runtime.

The installed ``AccelerANTgine_demo`` can profile a model on a selected provider. Fetch the
locked model as described in ``models/README.md``, then run, for example::

   AccelerANTgine_demo --onnx-only --model models/deim_dfine_n_coco.onnx --device cuda --device-id 0 --profile ort-profile

Use ``directml`` on Windows AMD GPUs, ``migraphx`` on Linux AMD GPUs, or ``xnnpack`` and ``dnnl``
for the CPU providers. The demo reads its model path, output layout and detector settings from a ``[model]`` table:
the shipped ``resources/configs/inference_config.toml``, compiled in, or the file ``--config <toml>`` names.
``output_layout`` takes ``auto`` or a ``kataglyphis.output`` metadata name (``xyxy_score_class``,
``cxcywh_objectness_scores``, ``cxcywh_scores_by_anchor``); an unknown name fails. A packaged demo
looks for the shipped config's model file in its package directory; ``--model`` overrides.
``labels`` is optional: left out, class names come from ``resources/coco-classes.txt``, compiled in. The device index is a
DXGI adapter index for DirectML and a provider device index for CUDA or MIGraphX. The demo prints
the generated JSON profile path. With ANTfrastructure checked out, confirm model operators ran
on the requested provider using ``python3 -I third_party/ANTfrastructure/shared/python/verify_ort_profile.py
<profile.json> --device cuda`` (use ``python`` on Windows). A MIGraphX profile names its provider
``MIGraphX``, which the checker expects for ``--device migraphx``; no profile from a card has been
checked with it (``BACKLOG.md``). The demo in a CPU package defaults
to CPU; NVIDIA packages default to CUDA, Linux AMD packages to MIGraphX, and Windows AMD packages
to DirectML. Pass ``--device cpu`` to override a GPU package's default. A requested provider that
cannot initialize fails instead of silently switching to CPU. CUDA first runs one kernel on the card:
on a card the package's ONNX Runtime has no kernel for (an RTX 20xx today) the request fails with
``ProviderUnavailable``, and the log names the card and its compute capability. Profiling is disabled unless ``--profile`` is
provided; an embedder can set ``SessionConfig::profiling_prefix`` and call ``end_profiling()``.
The Linux GPU workflow also runs the locked model on CPU from each finished package using both
the host and bundled glibc loaders. From an AMD package it then requires ``--device migraphx`` to fail
on the packaged plugin module: that host has no AMD runtime, and a CPU session in its place would be a
silent fallback. Its optional self-hosted GPU job profiles the packaged demo
from the tarball, extracted AppImage and extracted DEB; the runner needs ``dpkg-deb``. AppImage's
normal entrypoint launches the main application, not the demo. A package's CPU inference alone does
not establish GPU use.
To check the real video path as well, replace ``--onnx-only`` with ``--video-check``. This
creates one synthetic GStreamer video frame, preprocesses it through the same
``VideoDetectorPipeline`` used by applications, and runs the selected ONNX Runtime provider.
When ``--profile`` is supplied, verify that profile with the same provider checker. The GPU
workflow checks both the direct ONNX and video profiles; the video check does not need the
optional GStreamer tensor inference plugins.
The camera and video detection factories also accept a ``YoloConfig`` overload, so callers can
select its execution provider and device instead of the path-only factories' CPU default.
A stream that stops on its own fires no callback: ask ``has_ended()``, which is true after an
error or the end of the stream, and ``stream_error()``, which names the failing element and its
message (a camera that was unplugged, a device that is busy). ``GStreamerPipeline::pull_sample``
returns ``StreamError`` for a failed stream and ``BufferAllocationFailed`` for a frame that did
not come in time or a stream at its end.
The detector checks the model against the config when it starts and logs what differs: an input
that is not named ``images``, a fixed input size other than ``input_width`` by ``input_height``
(``InvalidInputShape``), a layout other than the one the model names, or corner rows without six
values (``InvalidOutputShape``). Corner rows (``xyxy_score_class``) come from an end-to-end model,
one row per object, and are not suppressed; the two raw layouts keep ``nms_threshold``.

These options require an ONNX Runtime with the requested provider and its runtime
dependencies. For a top-level Linux package build, ``-DKATAGLYPHIS_ORT_VARIANT=nvidia`` selects the
image's GPU ONNX Runtime and stages its CUDA provider; ``amd`` keeps the CPU ONNX Runtime and stages
AMD's plugin module ``libmigraphx-ep.so`` beside it, with the plugin's license texts. CPU is the
default. NVIDIA targets Linux x64 and arm64; AMD targets Linux x64.

MIGraphX on Linux is AMD's plugin execution provider
(`onnxruntime-ep-amdgpu <https://github.com/onnxruntime/onnxruntime-ep-amdgpu>`_), not a provider
built into ONNX Runtime; the ``:latest-rocm`` image carries no other since November 2026.

- **Where the module is looked for:** ``$ORT_AMDGPU_EP_ROOT/lib/libmigraphx-ep.so`` when that variable
  is not empty (``:latest-rocm`` sets it; every other image sets it to nothing); a root without the module
  is an error, never a fallback. With the variable empty: beside the loaded ONNX Runtime file, where a
  package carries it. The policy is the hub's ``ort_plugin_eps.hpp``.
- **Registration:** once per process, under the name ``MIGraphX``. AMD's module takes that name as its
  own, so a session and its profile say ``MIGraphX``, no longer ``MIGraphXExecutionProvider``. The
  registration stays until the process ends. When another library of the process has registered that
  name in the same ONNX Runtime, the engine uses its devices and does not register again.
- **The session:** one device the plugin offers and the option ``device_id``; ``--device-id N`` is the
  N-th offered device. The plugin has no memory-limit option.
- **Before it registers,** the engine copies a few bytes to the selected GPU; after 30 seconds without
  an answer the request fails.
- **What fails:** a missing module, a registration that fails (the module needs the host's ROCm and
  MIGraphX runtime and a card) and a device that is not offered are each ``ProviderUnavailable``;
  ``provider_error()`` and the log name the paths looked at and ONNX Runtime's reason. Such a request
  does not become a CPU session. Which operators the plugin then takes is what a profile from a card shows.

The plugin has not run from this library on an AMD card yet; the error paths and the calls are tested
against the real ONNX Runtime with a stand-in module (``BACKLOG.md``).
For a local investigation on AMD hardware, run:

.. code-block:: sh

   bash scripts/linux/diagnose-migraphx-detector.sh DEMO MODEL FIXTURE MODE NEW_EVIDENCE_DIR

Set ``MODE`` to ``exhaustive``, ``skip-rocblas`` or ``skip-no-mlir``. The evidence directory must be new. The diagnostic
compares two CPU and two same-session GPU detections and checks each operator profile using the
selected process-local setting. Exhaustive tuning has a four-minute limit. These experiments do
not qualify a package for release. The checks unset ``ORT_AMDGPU_EP_ROOT``, so ``DEMO`` must have the
plugin module beside its ONNX Runtime, as a package's demo has.
Configure with ``-DKATAGLYPHIS_TEST_MIGRAPHX=ON`` to include the commit suite's real GPU
regression on a MIGraphX host without ``ORT_MIGRAPHX_MODEL_CACHE_PATH``; it checks the Relu
result and profile. The default build omits this hardware-only test.
A GPU package requires
the matching vendor driver and CUDA/cuDNN or ROCm/MIGraphX runtime on the host; set its
``LD_LIBRARY_PATH`` when those libraries are outside the system loader's search path.
The package's GPU variant suffix keeps its archives distinct from CPU archives.
The Debian variants use the same ``accelerantgine`` package identity, so installing a
different variant replaces the installed one.
The Linux tarball and AppImage need the host EGL, Xext and Xrender libraries; on Debian or
Ubuntu install ``libegl1``, ``libxext6`` and ``libxrender1``. The Debian package declares them.
Use the registry's ``:latest-nvidia`` image for NVIDIA builds and ``:latest-rocm`` for AMD.
Packaging derives the provider's direct host dependencies from its ELF imports and rejects
unexpected imports or a host GPU SDK library copied into the package. Dynamically loaded
vendor files are also the host runtime's responsibility.

.. _gpu-package-candidates:

GPU package candidates run on request:
`Linux <https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/linux-gpu-candidate.yml>`__
(NVIDIA x64 and arm64, AMD x64) and
`Windows <https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/windows-gpu-candidates.yml>`__
(NVIDIA and AMD x64). Download a successful run's artifacts after signing in. They are unverified,
separate from releases, and need the host's GPU driver and runtime. Open blockers are in
``BACKLOG.md``; the CPU lanes are unaffected.

For a top-level Windows x64 GPU candidate, run
``Build-Windows.ps1 -BuildTargets clangcl-release -OrtVariant nvidia`` inside the registry's
``:winamd64-nvidia`` image, or use ``-OrtVariant amd`` inside ``:winamd64-rocm``. The optional
``-ParallelJobs 8`` limits compiler concurrency on a local machine; omitting it retains the
existing default. The NVIDIA variant stages the CUDA execution provider; the AMD variant uses
DirectML. The NVIDIA
machine needs a compatible NVIDIA driver and CUDA/cuDNN runtime. Both GPU packages let an
embedder explicitly select CPU as well. The image inputs can be checked without building with
``pwsh -File scripts/windows/Test-WindowsGpuImage.ps1 -Variant nvidia -OnnxRoot $env:ONNX_ROOT -WheelDir $env:PYTHON_WHEELS``
or ``-Variant amd`` in the matching registry image. The NVIDIA check requires x64 core, shared and CUDA
provider DLLs matching the same wheel. The AMD check also requires x64 DirectML matching
that wheel, as does the NVIDIA check when the image includes DirectML.
The DirectML DLL is checked against the image copy and covered by the existing vendor-license
notice. Its upstream redistributable source and original license text have not been independently
verified for these GPU images; see ANTfrastructure backlog CON180.
The candidate build verifies the finished ZIP, MSI and MSIX provider bytes. An isolated NVIDIA
image build with a proposed hub overlay produced all three formats before GStreamer plugin
staging was added; its extracted ZIP ran CPU inference on a clean-path host using a separately
supplied test demo and model. A subsequent
plugin-bearing build stopped at the missing media license provenance gate described above.
The NVIDIA host still needs the compatible CUDA/cuDNN runtime; the local test machine had no
NVIDIA GPU and an explicit CUDA request failed. An AMD-image build also stopped at the media
license gate. Its retained binaries ran CPU and DirectML inference, and a separate instrumented
test build profiled a model operator on the host's AMD adapter. These results do not verify a
finished plugin-bearing GPU package or execution on every target machine.
The manually dispatched Windows GPU workflow labels its outputs unverified and is separate
from releases. Linux and Windows candidate uploads use attempt-specific names and are not
overwritten; rerun the producer as well when repeating a downstream-only check. The MSI upgrade identity and MSIX
package identity are shared with the CPU build, so switching variants replaces or requires
uninstalling the existing installation; they cannot be installed side by side. Windows ARM
GPU packages are excluded. Neither these checks nor a package build prove GPU inference.

Both candidate workflows accept an optional ``invocation-scope``. Its default, ``default``,
keeps the usual artifact names. A caller invoking a workflow more than once in the same run
for overlapping GPU targets must use a distinct scope for each invocation: candidate
artifacts and concurrency groups include that scope. Scopes start with a lowercase letter,
contain only lowercase letters, digits or hyphens, and are at most 32 characters. Reusing a
scope for overlapping calls can cancel or fail one call; it does not replace prior artifacts.
Concurrency is applied per build, clean-host, profile or staging job and GPU target after
scope validation. A later ordinary dispatch therefore queues or cancels matching jobs,
not an entire earlier workflow; jobs in other phases may still finish.

Linux GPU packaging requires the shared ANTfrastructure staging and external-runtime closure APIs.
The recorded hub pin has them, and configure checks for them (``cmake/OrtPackageVariant.cmake``);
what still stops a candidate is in ``BACKLOG.md``. The manually dispatched
``Linux GPU package candidates`` workflow is separate from releases and labels its artifacts
unverified by default; its clean-host job checks CPU inference, not GPU inference. Its optional
``gpu-tuple`` input defaults to ``all`` and also accepts ``nvidia-x64``, ``nvidia-arm64`` or
``amd-x64``; selecting one runs that combination independently of the others.
If one build fails, clean-host checks still run for the other selected candidates; a missing
candidate fails its own check. Hardware profiling and promotion wait for all selected builds
and clean-host checks, so select a single tuple to verify it independently of a failing one.
The ``promote-verified`` input requires ``verify-gpu`` and passing CPU/GPU detector parity on
supported hardware before any package is staged. It requires matching clean-host and hardware
profile receipts from the current run attempt for each tuple's DEB, tarball and AppImage.
The checked artifact is separate from releases. The receipts rely on trusted workflow
and GPU runners; they are not independently signed.
On 2026-10-30 an isolated
AMD x64 release build with those shared changes overlaid matched
the core and provider files to one ONNX Runtime wheel, passed the notices gate, and produced a
TGZ that started on clean Ubuntu with the host and bundled glibc. A later isolated build also
checked the final AMD DEB and AppImage against the same wheel and started both on clean Ubuntu
with each loader path. It did not run a model on an AMD GPU. A successful package build does
not prove GPU execution: verify a model on the target GPU.

Logging
-------

The library and the CLI log through ``kataglyphis::log``. A build with ``NDEBUG`` (Release,
RelWithDebInfo) prints warnings and errors only; a Debug build prints everything.
``ACCELERANTGINE_LOG_LEVEL`` (``debug``, ``info``, ``warning``, ``error`` or ``off``) overrides
that default for any program that loads the library, and the CLI's ``--log_level`` takes the same
values. An embedder can route messages with ``kataglyphis::log::set_sink``. Streaming errors still
reach ``set_error_callback``; logging only adds text. Messages are UTF-8, a path in one included:
``kataglyphis::log::path_text`` writes it, where ``path::string()`` gives the Windows ANSI code page
and throws for a letter outside it.

.. code-block:: sh

   AccelerANTgine --webrtc --source test --log_level info
   ACCELERANTGINE_LOG_LEVEL=debug AccelerANTgine --webrtc --source test

``--webrtc`` exits 1 when the stream fails, for example on a missing codec or a refused signalling
connection. A stop signal and the end of a finite source exit 0. It does not reconnect: a signalling
server that restarts ends the stream with exit 1, and the service manager that runs it (a systemd unit
with ``Restart=on-failure``, a Windows service's recovery actions) starts it again. A config's
``reconnectionTimeoutMs`` is read by nothing and ignored.

Clone The Repository
--------------------

.. code-block:: bash

   git clone --recurse-submodules https://github.com/Kataglyphis/AccelerANTgine.git

Cloned without submodules:

.. code-block:: bash

   git submodule update --init --recursive

Available Build Presets
-----------------------

``CMakePresets.json`` defines them per platform:

- Linux debug: ``linux-debug-clang``, ``linux-debug-GNU``
- Linux thread sanitizer: ``linux-debug-clang-tsan``
- Linux fuzzing: ``linux-fuzz-clang``
- Linux profile: ``linux-profile-clang``, ``linux-profile-GNU``
- Linux RelWithDebInfo: ``linux-RelWithDebInfo-clang``, ``linux-RelWithDebInfo-GNU``
- Linux release: ``linux-release-clang``, ``linux-release-GNU``
- Linux riscv64 cross build: ``linux-riscv64-cross``
- Windows debug: ``x64-ClangCL-Windows-Debug``, ``x64-MSVC-Windows-Debug``
- Windows profile: ``x64-ClangCL-Windows-Profile``
- Windows RelWithDebInfo: ``x64-ClangCL-Windows-RelWithDebInfo``
- Windows release: ``x64-ClangCL-Windows-Release``, ``x64-MSVC-Windows-Release``

Most Linux presets share ``build/``; ``linux-debug-clang-tsan``, ``linux-fuzz-clang``,
``linux-release-clang``, ``linux-riscv64-cross`` and every Windows preset have their own
(``binaryDir`` in ``CMakePresets.json``). When you switch compilers in ``build/``, configure with
``cmake --preset <name> --fresh``. From the directory you cloned the repo into:

.. code-block:: bash

   # enlisting all available presets
   cmake --list-presets=all
   cmake --preset <configurePreset-name>
   cmake --build --preset <buildPreset-name>

Release Hardening
^^^^^^^^^^^^^^^^^

``myproject_ENABLE_HARDENING`` is on by default, so every preset hardens. The release presets
and every clang-cl preset also set it explicitly. With GCC or Clang on Linux it adds:

- ANTfrastructure's ``Hardening.cmake`` flags: ``-D_FORTIFY_SOURCE=3``,
  ``-fstack-protector-strong``, ``-fstack-clash-protection``, ``-fcf-protection`` where the target
  supports it, and ``_GLIBCXX_ASSERTIONS``;
- the same compile flags on the statically linked dependencies in ``third_party/``, whose code
  ships inside the CLI;
- PIE executables and ``-z relro -z now`` links (``cmake/ProjectOptions.cmake``).

On clang-cl (through the hidden ``windows-clangcl``) it adds ``/sdl`` and ``/guard:cf`` on the
compile, ``/NXCOMPAT /DYNAMICBASE /guard:cf`` (plus ``/CETCOMPAT`` on x64) on the link, and
``Build-Windows.ps1`` grades the CLI, the demo and the DLL with the hub's ``Assert-PeHardening``
(ASLR, high-entropy ASLR, DEP and the CFG bit). The MSVC presets leave it off, and Android builds
configure without these presets and stay off too.

``scripts/linux/ci-release.sh`` checks the result with ``scripts/linux/verify-package-hardening.sh``
inside both the ``.deb`` and the ``.tar.gz``:

.. list-table::
   :header-rows: 1

   * - ELF
     - Required
   * - ``AccelerANTgine`` (the CLI)
     - PIE (type ``DYN`` with ``INTERP``), BIND_NOW, ``__stack_chk_fail``, a ``__*_chk`` import
   * - ``AccelerANTgine_demo``
     - PIE, BIND_NOW, ``__stack_chk_fail``
   * - ``libAccelerANTgine.so``
     - BIND_NOW, ``__stack_chk_fail``, a ``__*_chk`` import

The demo calls no libc function that ``_FORTIFY_SOURCE`` can bound, so it has no ``__*_chk``
import to require. The gate does not check CET/IBT notes, ``GNU_RELRO`` segments, static
linking, the other bundled libraries, the AppImage or the Flatpak. Run it on any package directory
with ``bash scripts/linux/verify-package-hardening.sh build-release``;
``scripts/linux/tests/test-verify-package-hardening.sh`` (lint-gates lane) builds synthetic
packages with each property removed.

The Rust Crate
^^^^^^^^^^^^^^

``Src/rusty_code`` is built and linked into every build, on every platform and preset; the
commit suite calls both of its exports. There is no switch: ``RUST_FEATURES`` is gone
(owner, 2026-10-20). On Windows the crate must be MSVC ABI compatible, so its C++ is compiled
with the compiler CMake was configured with: ``Src/CMakeLists.txt`` hands ``CC``/``CXX`` to
cargo (``corrosion_set_env_vars``), which is clang-cl under the ClangCL presets.
(``Src/rusty_code/.cargo/config.toml`` is empty.)

``cxxbridge`` needs no install by hand: ``corrosion_add_cxxbridge`` uses one on
``PATH`` only when its version equals the ``cxx`` version in
``Src/rusty_code/Cargo.lock``, and otherwise builds that exact
``cxxbridge-cmd`` into the build tree.

.. _linux-build-and-test:

Linux Build And Test
--------------------

A direct debug build with presets, in the family image:

.. code-block:: bash

   cmake --preset linux-debug-clang
   cmake --build --preset linux-debug-clang
   python3 -I third_party/ANTfrastructure/linux/scripts/lib/fetch-data-lock.py --lock models/models.lock
   ctest --test-dir build --no-tests=error --output-on-failure

The golden suite reads the locked model and fails without it, so fetch it before ctest.
``ci-run-all.sh --part build-test`` (below) does all of this the way CI does, with UBSan made fatal.

``scripts/linux/ci-run-all.sh`` runs the whole CI path: initialization and dependency checks,
the debug build and tests, coverage, static analysis and formatting checks, profile benchmark
builds, release packaging and the Sphinx docs (the chain in order: ``AGENTS.md`` § 5).
``--part`` runs one part of it, as each step of the Linux lane does: ``build-test``,
``coverage``, ``static``, ``bench``, ``python``, ``skips``, ``release`` or ``docs``. For
example:

.. code-block:: bash

   bash scripts/linux/ci-run-all.sh \
     --compiler clang \
     --runner ubuntu-26.04 \
     --arch x64 \
     --build-type Debug \
     --build-dir build \
     --build-release-dir build-release

Windows
-------

The Windows CLI and demo executables embed the project icon using the shared
ANTfrastructure CMake resource helper.

Build in the Windows container, then run on the Windows host: :doc:`windows_workflow`.

.. _python-bindings:

Python Bindings
---------------

The library is also exposed to Python through nanobind: the module lives in
``Bindings/python`` (``kataglyphis_inference``), its tests in ``Test/python``.

- **Windows:** ``scripts/windows/Build-PythonBindings.ps1`` (or
  ``Invoke-ContainerPythonBindings.ps1``, which runs it inside the ANTfrastructure Windows
  image) builds the module and stages the package, with its GStreamer and chain ONNX Runtime
  DLLs, into ``build-python/python``. It does not run ``Test/python``: that is the
  ``python_bindings`` ctest, registered only by a ``KATAGLYPHIS_BUILD_PYTHON_BINDINGS=ON``
  configure with ``BUILD_TESTING`` on and pytest importable.
- **Linux:** the clang leg of both Linux lanes builds two wheels with
  ``scripts/linux/ci-python-bindings.sh``: ``cp3XY-cp3XY`` for the GIL interpreter and
  ``cp3XY-cp3XYt`` for the image's free-threaded build of the hub's ``PYTHON_VERSION``. Each is installed into its own venv and
  runs ``Test/python``. The free-threaded one first goes through ANTfrastructure's
  ``free-threaded-wheel.py prove``, which fails when loading the module re-enables the GIL. The
  wheels upload as ``python-wheels-<arch>``. They are ``linux_<arch>`` wheels: GStreamer and
  ONNX Runtime come from the image, not from the wheel.
- **Type stub:** ``Bindings/python/kataglyphis_inference/_core.pyi`` is a tracked copy of the
  stub nanobind's stubgen generates, so type checkers resolve ``._core`` without a build. The
  Linux lane compares it with each wheel's stub (``scripts/linux/check-python-stub.py``) and
  fails on a difference; after changing the bindings, copy the wheel's stub over it.

Without the GIL the module stays safe through its own locks; which ones, and what a new bound
class needs: ``AGENTS.md`` § 4.

.. _build-docs:

Build Documentation
-------------------

The Sphinx project lives under ``docs/``. On Linux the CI docs script installs the required
packages and builds the docs:

.. code-block:: bash

   bash scripts/linux/ci-docs.sh \
     --workspace-dir "$(pwd)" \
     --compiler clang \
     --runner ubuntu-26.04 \
     --docs-out build/build/html

A direct docs build, written to ``docs/build/html/index.html``, from the repository root (the
family theme in ``pyproject.toml`` is a path into the recursive submodule checkout, and it needs
Python 3.14 or newer):

.. code-block:: bash

   uv sync --locked --only-group docs --python 3.14
   source .venv/bin/activate
   cd docs && make html

CI builds the site in the clang x64 lane and publishes it through ANTfrastructure's
``build-docs.yml``, whose link gate fails on a dead internal link or anchor. The same gate over a
local build:

.. code-block:: bash

   python3 third_party/ANTfrastructure/linux/scripts/verify_site_links.py docs/build/html
