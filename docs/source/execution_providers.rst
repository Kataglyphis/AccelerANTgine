Execution Providers And GPU Packages
====================================

How to pick the hardware a model runs on, how to profile it there, and what the GPU packages need.
Installing and building: :doc:`getting_started`.

Choosing A Provider
-------------------

The library API defaults to CPU. Embedders can choose ``ExecutionProvider::Cuda`` for NVIDIA,
``ExecutionProvider::MigraphX`` for AMD on Linux, ``ExecutionProvider::DirectML`` for a
DirectX 12 GPU on Windows, ``ExecutionProvider::Qnn`` or ``ExecutionProvider::SpacemiT`` for an NPU
(see below), or the CPU providers ``ExecutionProvider::Xnnpack`` and
``ExecutionProvider::Dnnl`` in either ``SessionConfig`` or ``YoloConfig``. The Python bindings
expose these values as ``ExecutionProvider``, the one enum the detector and the text generator share,
with ``execution_provider`` and ``device_id`` fields.
For the locked DEIM model, Python callers must also set ``YoloConfig.output_layout`` to
``YoloOutputLayout.CornersScoreClass`` or ``Auto``; the default ``CenterObjectnessScores`` is for YOLOv5 rows.
The existing ``enable_cuda`` field remains supported. A conflicting provider and CUDA request or a
negative device ID fails initialization with ``SessionCreationFailed``. A provider the loaded ONNX
Runtime was not built with, or one it lists but cannot load, fails with ``ProviderUnavailable``
and ``OnnxInferenceEngine::provider_error()`` holds ONNX Runtime's reason; ``provider_available()``
asks the runtime first. CUDA, MIGraphX and the two NPUs are plugin modules: for them ``provider_available()`` says
whether the module is on disk, and a missing module, a failed registration or a device the plugin does
not offer is ``ProviderUnavailable`` as well (see below).
The chain ONNX Runtime in ``:latest`` builds XNNPACK on every architecture,
so ``xnnpack`` runs on amd64 and arm64. It builds DNNL on amd64 only, and a host without oneDNN's
library (``libdnnl.so.3``, on Windows ``dnnl.dll``) answers ``ProviderUnavailable``.
A process that finds ``libonnxruntime.so.1`` through ``/opt/opencv5/lib`` cannot load any
provider library either: ONNX Runtime looks for them beside the path it was loaded from.

``SessionConfig::intra_op_num_threads`` (``YoloConfig`` too) sets ONNX Runtime's intra-op thread
count, and the pools of XNNPACK and DNNL get the same number. The ``[model]`` table's ``intra_op_threads``
key sets it from ``resources/configs/inference_config.toml``, and the demo's ``--threads <n>`` overrides both.
Without either, or with 0 in the file, a session takes one thread less than the usable CPUs, at least 1 and at
most 8. ``applied_intra_op_num_threads()`` reports what the session
options received. ONNX Runtime may still run
unsupported model operations on its CPU provider. DirectML sessions use sequential execution,
disable memory patterns and serialize inference calls as required by ONNX Runtime. MIGraphX sessions
serialize the calls too: two threads in its first run would crash it.

Profiling A Provider
--------------------

The installed ``AccelerANTgine_demo`` can profile a model on a selected provider. Fetch the
locked model as described in ``models/README.md``, then run, for example::

   AccelerANTgine_demo --onnx-only --model models/deim_dfine_n_coco.onnx --device cuda --device-id 0 --profile ort-profile

Use ``directml`` on Windows AMD GPUs, ``migraphx`` on Linux AMD GPUs, ``qnn`` or ``spacemit`` on an NPU, or
``xnnpack`` and ``dnnl`` for the CPU providers. The demo reads its model path, output layout and detector settings from a ``[model]`` table:
the shipped ``resources/configs/inference_config.toml``, compiled in, or the file ``--config <toml>`` names.
``output_layout`` takes ``auto`` or a ``kataglyphis.output`` metadata name (``xyxy_score_class``,
``cxcywh_objectness_scores``, ``cxcywh_scores_by_anchor``); an unknown name fails. A packaged demo
looks for the shipped config's model file in its package directory; ``--model`` overrides.
``labels`` is optional: left out, class names are the COCO list compiled into OxidANT, the same as ``resources/coco-classes.txt``. The device index is a
DXGI adapter index for DirectML, the card's number in CUDA, or the N-th device MIGraphX offers. The demo prints
the generated JSON profile path. With ANTfrastructure checked out, confirm model operators ran
on the requested provider using ``python3 -I third_party/ANTfrastructure/shared/python/verify_ort_profile.py
<profile.json> --device cuda`` (use ``python`` on Windows). A MIGraphX profile names its provider
``MIGraphX``, which the checker expects for ``--device migraphx``. The demo in a CPU package defaults
to CPU; NVIDIA packages default to CUDA, Linux AMD packages to MIGraphX, and Windows AMD packages
to DirectML. Pass ``--device cpu`` to override a GPU package's default. A requested provider that
cannot initialize fails instead of silently switching to CPU. CUDA first runs one kernel on the card:
on a card the package's ONNX Runtime has no kernel for (an A100 today) the request fails with
``ProviderUnavailable``, and the log names the card and its compute capability. Profiling is disabled unless ``--profile`` is
provided; an embedder can set ``SessionConfig::profiling_prefix`` and call ``end_profiling()``.
The Linux GPU workflow also runs the locked model on CPU from each finished package using both
the host and bundled glibc loaders. From a GPU package it then requires the package's own device to fail
on the packaged plugin module: that host has no GPU runtime, and a CPU session in its place would be a
silent fallback. The check on a machine with the GPU (:ref:`gpu-package-candidates`) profiles the packaged demo
from the tarball, extracted AppImage and extracted DEB; the machine needs ``dpkg-deb``. AppImage's
normal entrypoint launches the main application, not the demo. A package's CPU inference alone does
not establish GPU use.
To check the real video path as well, replace ``--onnx-only`` with ``--video-check``. This
creates one synthetic GStreamer video frame, preprocesses it through the same
``VideoDetectorPipeline`` used by applications, and runs the selected ONNX Runtime provider.
When ``--profile`` is supplied, verify that profile with the same provider checker. The check of a
GPU package verifies both the direct ONNX and video profiles; the video check does not need the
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

GPU Packages
------------

These options require an ONNX Runtime with the requested provider and its runtime
dependencies. For a top-level Linux package build, ``-DKATAGLYPHIS_ORT_VARIANT=nvidia`` selects the
image's GPU ONNX Runtime and stages its CUDA plugin module beside it; ``amd`` keeps the CPU ONNX Runtime and
stages AMD's plugin module ``libmigraphx-ep.so`` beside it, with the plugin's license texts. CPU is the
default. NVIDIA targets Linux x64 and arm64; AMD targets Linux x64.

CUDA
----

CUDA is ONNX Runtime's own plugin execution provider. The NVIDIA images carry no other form of it.

- **Where the module is looked for:** beside the loaded ONNX Runtime file, where the image and the packages
  have it: ``libonnxruntime_providers_cuda.so``, or ``onnxruntime_providers_cuda.dll`` on Windows. No variable
  names another place.
- **Registration:** as for MIGraphX below, under the name ``CUDAExecutionProvider``.
- **The session:** ``--device-id N`` is the card that CUDA counts as N, in whatever order the plugin lists them.
- **What fails:** a missing module, a registration that fails (the module needs the host's CUDA and cuDNN), a
  card that is not there and a card without a kernel are each ``ProviderUnavailable``, with the reason in
  ``provider_error()`` and the log.

The packages of 0.0.6 ran on an RTX 2080: all model operators ran there, and the detections match the CPU's.
Those of 0.0.7 ran on no card.

MIGraphX On Linux
-----------------

MIGraphX on Linux is AMD's plugin execution provider
(`onnxruntime-ep-amdgpu <https://github.com/onnxruntime/onnxruntime-ep-amdgpu>`_), not a provider
built into ONNX Runtime; the ``:latest-rocm`` image carries no other.

- **Where the module is looked for:** ``$ORT_AMDGPU_EP_ROOT/lib/libmigraphx-ep.so`` when that variable
  is not empty (``:latest-rocm`` sets it; every other image sets it to nothing); a root without the module
  is an error, never a fallback. With the variable empty: beside the loaded ONNX Runtime file, where a
  package carries it. The policy is the hub's; OxidANT carries it out.
- **Registration:** once per process, under the name ``MIGraphX``. AMD's module takes that name as its
  own, so a session and its profile say ``MIGraphX``, no longer ``MIGraphXExecutionProvider``. The
  registration stays until the process ends. When another library of the process has registered that
  name in the same ONNX Runtime, the engine uses its devices and does not register again.
- **The session:** one device the plugin offers and the option ``device_id``; ``--device-id N`` is the
  N-th offered device. The plugin has no memory-limit option.
- **The first load** compiles the model for the card, which can take ten minutes. The result stays in the user's
  cache folder, in ``kataglyphis/migraphx``, so a later load is quick. OxidANT's apps use the same folder.
- **Before it registers,** the engine copies a few bytes to the selected GPU; after 30 seconds without
  an answer the request fails.
- **What fails:** a missing module, a registration that fails (the module needs the host's ROCm and
  MIGraphX runtime and a card) and a device that is not offered are each ``ProviderUnavailable``;
  ``provider_error()`` and the log name the paths looked at and ONNX Runtime's reason. Such a request
  does not become a CPU session. Which operators the plugin then takes is what a profile from a card shows.

The packages of 0.0.7 ran on an RX 9070 XT: all model operators ran there, and the detections match the CPU's.

NPUs
----

Two NPUs have a plugin too. No package of ours carries one, and this library has not run on either yet. OxidANT's
session, the same code, ran on a Snapdragon X under Windows, and nowhere on a K3.

- ``qnn`` is the NPU of a Snapdragon, on arm64 Windows and Linux. The module is Qualcomm's, below ``$ORT_QNN_EP_ROOT``
  or beside ONNX Runtime.
- ``spacemit`` is the AI cores of a SpacemiT K3, on riscv64 Linux. The module is SpacemiT's, below
  ``$ORT_SPACEMIT_EP_ROOT`` or beside ONNX Runtime.

A machine has one NPU, so only ``device_id`` 0 is valid. Everywhere else both are ``ProviderUnavailable``.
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

GPU Package Candidates
----------------------

GPU package candidates run on request:
`Linux <https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/linux-gpu-candidate.yml>`__
(NVIDIA x64 and arm64, AMD x64) and
`Windows <https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/windows-gpu-candidates.yml>`__
(NVIDIA and AMD x64). Download a successful run's artifacts after signing in. They are unverified
and need the host's GPU driver and runtime. Open blockers are in ``BACKLOG.md``.

A release ships a GPU package only after it ran on a GPU. No hosted runner has one, so the owner's machine
proves it. ANTfrastructure describes the
`receipts <https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/gpu-hand-receipts.md>`__ in full, and
``.github/gpu-packages.json`` names our packages and their checks:

1. A candidate workflow builds the packages. Its ``clean-host`` job runs the same bytes on a runner without a GPU,
   on the CPU.
2. On a machine with the card, check out the run's commit and check the same run's packages::

      python3 third_party/ANTfrastructure/shared/python/gpu_hand_run.py <run id> linux-amd-x64

   The other variants are ``linux-nvidia-x64``, ``windows-nvidia-x64`` and ``windows-amd-x64``. Windows starts it with
   ``python``. ``--device-index`` names another card than the first.

   Both Linux variants also run under WSL. The check cannot write into the checkout there, so fetch the model before
   it::

      python3 -I third_party/ANTfrastructure/linux/scripts/lib/fetch-data-lock.py --lock models/models.lock

   For the first NVIDIA run under WSL, add ``--copy-cuda``. It fetches the CUDA libraries that the check needs.

3. A release waits for the owner's approval. Its ``gpu-promote`` job then compares both receipts with the packages,
   and without them the release fails.

Nobody has a Linux arm64 machine with an NVIDIA card. Those packages are built and checked on the CPU, but no
release ships them.

For a top-level Windows x64 GPU candidate, run
``Build-Windows.ps1 -BuildTargets clangcl-release -OrtVariant nvidia`` inside the registry's
``:winamd64-nvidia`` image, or use ``-OrtVariant amd`` inside ``:winamd64-rocm``. The optional
``-ParallelJobs 8`` limits compiler concurrency on a local machine. The NVIDIA variant stages the CUDA execution provider; the AMD variant uses
DirectML. The NVIDIA
machine needs a compatible NVIDIA driver and CUDA/cuDNN runtime. Both GPU packages let an
embedder explicitly select CPU as well. The image inputs can be checked without building with
``pwsh -File scripts/windows/Test-WindowsGpuImage.ps1 -Variant nvidia -OnnxRoot $env:ONNX_ROOT -WheelDir $env:PYTHON_WHEELS``
or ``-Variant amd`` in the matching registry image. The NVIDIA check requires x64 core, shared and CUDA
provider DLLs matching the same wheel. The AMD check also requires x64 DirectML matching
that wheel, as does the NVIDIA check when the image includes DirectML. An image's DNNL provider must match too.
The DirectML DLL is checked against the image copy and covered by the vendor-license notice.
The candidate build verifies the finished ZIP, MSI and MSIX provider bytes.
Linux and Windows candidate uploads use attempt-specific names and are not
overwritten; a re-run of single jobs does not find the others' uploads, so choose *Re-run all jobs*. The MSI upgrade identity and MSIX
package identity are shared with the CPU build, so switching variants replaces or requires
uninstalling the existing installation; they cannot be installed side by side. Windows ARM
GPU packages are excluded. Neither these checks nor a package build prove GPU inference.

To compare the detections of a Windows package alone, unpack its ZIP and give the check the folder of
``AccelerANTgine_demo.exe``::

   python -I scripts/windows/check_gpu_detector_parity.py <folder> --device directml

Use ``--device cuda`` for NVIDIA, and ``--directml-index`` when the AMD card is not the first DXGI adapter. The demo
detects the objects of one photo on the CPU and twice on the GPU. The check fails when the results differ, or when a run
used another provider. ``Test-GpuPackage.ps1``, the check for the receipt, ends with it.

Both candidate workflows accept an optional ``invocation-scope``. Its default, ``default``,
keeps the usual artifact names. A caller invoking a workflow more than once in the same run
for overlapping GPU targets must use a distinct scope for each invocation: candidate
artifacts and concurrency groups include that scope. Scopes start with a lowercase letter,
contain only lowercase letters, digits or hyphens, and are at most 32 characters. Reusing a
scope for overlapping calls can cancel or fail one call; it does not replace prior artifacts.
Concurrency is applied per build or clean-host job and GPU target after
scope validation. A later ordinary dispatch therefore queues or cancels matching jobs,
not an entire earlier workflow; jobs in other phases may still finish.

Linux GPU packaging requires the shared ANTfrastructure staging and external-runtime closure APIs.
The recorded hub pin has them, and configure checks for them (``cmake/OrtPackageVariant.cmake``);
what still stops a candidate is in ``BACKLOG.md``. The clean-host job of ``Linux GPU package candidates``
checks CPU inference, not GPU inference. The workflow's optional
``gpu-tuple`` input defaults to ``all`` and also accepts ``nvidia-x64``, ``nvidia-arm64`` or
``amd-x64``; selecting one runs that combination independently of the others.
If one build fails, clean-host checks still run for the other selected candidates; a missing
candidate fails its own check. The receipts rely on trusted workflows and on the owner's machine;
they are not independently signed.
