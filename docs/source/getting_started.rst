Getting Started
===============

Prerequisites
-------------

- C++23 or newer and C17 or newer; optional: the newest clang, installed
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

Every `release <https://github.com/Kataglyphis/AccelerANTgine/releases/latest>`_
carries a ``.deb``, a tarball and an AppImage for x86_64 and aarch64, the Windows
installers for x64 and arm64 (setup ``.exe``, MSI, MSIX and zip), and a ``SHA256SUMS``. The
Linux packages bring the C++ runtime, ONNX Runtime, the C library and the image's own GStreamer
with its plugins. Which release first did what: ``CHANGELOG.md``.
Packaged Linux launchers clear inherited GStreamer plugin, scanner and registry
settings so the shipped plugins load, and the shipped ``gst-plugin-scanner`` writes the registry;
library embedders keep their own settings.

.. code-block:: sh

   sha256sum --check --ignore-missing SHA256SUMS
   sudo apt install ./AccelerANTgine-*-Linux-$(uname -m).deb   # or: unpack the tarball, run usr/bin/AccelerANTgine
   AccelerANTgine --version

Every package carries the project license and the list of its third-party components with their
license texts: :doc:`third_party_licenses`.

Windows GPU builds stage the image's GStreamer plugins, its plugin scanner and their runtime
dependencies in the package. The standalone Windows executables clear inherited plugin, scanner and registry
settings when the bundled plugin directory is present; library embedders retain their settings.
``AccelerANTgine --gst_check`` verifies the required elements, their origin and a working scanner;
on Windows it treats the Linux-only camera sources as optional. Windows CPU packages stage no
plugins, so their media support depends on the host's GStreamer. What still blocks the Windows
plugin set is in ``BACKLOG.md``.

Execution Providers
-------------------

The library defaults to CPU. CUDA, MIGraphX, DirectML, XNNPACK, DNNL, two NPUs, the GPU packages and the
GPU package candidates: :doc:`execution_providers`.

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

They inherit the hub's hidden bases. ``CMakePresets.json`` defines them per platform:

- Linux debug: ``linux-debug-clang``, ``linux-debug-GNU``
- Linux thread sanitizer: ``linux-debug-tsan-clang``
- Linux fuzzing: ``linux-fuzz-clang``
- Linux profile: ``linux-profile-clang``, ``linux-profile-GNU``
- Linux RelWithDebInfo: ``linux-RelWithDebInfo-clang``, ``linux-RelWithDebInfo-GNU``
- Linux release: ``linux-release-clang``, ``linux-release-GNU``
- Linux riscv64 cross build: ``linux-riscv64-cross``
- Windows debug: ``x64-ClangCL-Windows-Debug``
- Windows profile: ``x64-ClangCL-Windows-Profile``
- Windows RelWithDebInfo: ``x64-ClangCL-Windows-RelWithDebInfo``
- Windows release: ``x64-ClangCL-Windows-Release``

Most Linux presets share ``build/``; ``linux-debug-tsan-clang``, ``linux-fuzz-clang``,
``linux-riscv64-cross`` and every Windows preset have their own
(``binaryDir`` in ``CMakePresets.json``). When you switch compilers in ``build/``, configure with
``cmake --preset <name> --fresh``. From the directory you cloned the repo into:

.. code-block:: bash

   # enlisting all available presets
   cmake --list-presets=all
   cmake --preset <configurePreset-name>
   cmake --build --preset <buildPreset-name>

Release Hardening
^^^^^^^^^^^^^^^^^

Every preset hardens. The flags, the Windows checks and the package gate are in
:doc:`ci` (*Hardening*).

The Rust Crate
^^^^^^^^^^^^^^

``kataglyphis_accel_bridge`` of the ``third_party/OxidANT`` submodule is built and linked into every
build, on every platform and preset; the commit suite calls it through cxx. There is no switch. It
carries the :ref:`text engine <text-engine>` and the :doc:`detector's maths <inference_preprocessing>`. Debug builds take Cargo's ``dev`` profile, the
others OxidANT's ``bridge`` profile. Both unwind, so the bridge catches a Rust panic. The configure
stops on a ``bridge`` profile that aborts (``cmake/OxidantBridge.cmake``).

On Windows the crate must be MSVC ABI compatible, so its C++ is compiled
with the compiler CMake was configured with: ``Src/CMakeLists.txt`` hands ``CC``/``CXX`` to
cargo (``corrosion_set_env_vars``), which is clang-cl under the ClangCL presets.

``cxxbridge`` needs no install by hand: ``corrosion_add_cxxbridge`` uses one on
``PATH`` only when its version equals the ``cxx`` version in
``third_party/OxidANT/Cargo.lock``, and otherwise builds that exact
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
builds, release packaging and the Sphinx docs (the chain in order: :doc:`ci`).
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

Build in the Windows container, then run on the Windows host: :doc:`windows_workflow`.

.. _python-bindings:

Python Bindings
---------------

The library is also exposed to Python through nanobind: the module lives in
``Bindings/python`` (``kataglyphis_inference``), its tests in ``Test/python``.

- Windows: ``scripts/windows/Build-PythonBindings.ps1`` (or
  ``Invoke-ContainerPythonBindings.ps1``, which runs it inside the ANTfrastructure Windows
  image) builds the module and stages the package, with its GStreamer and chain ONNX Runtime
  DLLs, into ``build-python/python``. It does not run ``Test/python``: that is the
  ``python_bindings`` ctest, registered only by a ``KATAGLYPHIS_BUILD_PYTHON_BINDINGS=ON``
  configure with ``BUILD_TESTING`` on and pytest importable.
- Linux: the clang leg of both Linux lanes builds two wheels with
  ``scripts/linux/ci-python-bindings.sh``: ``cp3XY-cp3XY`` for the GIL interpreter and
  ``cp3XY-cp3XYt`` for the image's free-threaded build of the hub's ``PYTHON_VERSION``. Each is installed into its own venv and
  runs ``Test/python``. The free-threaded one first goes through ANTfrastructure's
  ``free-threaded-wheel.py prove``, which fails when loading the module re-enables the GIL. The
  wheels upload as ``python-wheels-<arch>``. They are ``linux_<arch>`` wheels: GStreamer and
  ONNX Runtime come from the image, not from the wheel.
- Type stub: ``Bindings/python/kataglyphis_inference/_core.pyi`` is a tracked copy of the
  stub nanobind's stubgen generates, so type checkers resolve ``._core`` without a build. The
  Linux lane compares it with each wheel's stub (``scripts/linux/check-python-stub.py``) and
  fails on a difference; after changing the bindings, copy the wheel's stub over it.

Without the GIL the module stays safe through its own locks; which ones, and what a new bound
class needs: :doc:`engineering_notes` (*Python bindings*).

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

A direct docs build, written to ``docs/build``, from the repository root (the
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
