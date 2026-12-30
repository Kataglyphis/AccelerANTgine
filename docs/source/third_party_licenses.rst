Licenses And Third-Party Notices
================================

AccelerANTgine is MIT licensed (``LICENSE``). Every package also carries the license texts of the
open-source and redistributable components it contains, and a list that names each one.

What Each Package Carries
-------------------------

.. list-table::
   :header-rows: 1

   * - Package
     - Project license
     - Third-party list and texts
   * - Linux ``.deb``, ``.tar.gz``, AppImage, Flatpak
     - ``share/licenses/AccelerANTgine/LICENSE``
     - ``THIRD-PARTY-NOTICES.txt`` under ``share/licenses/AccelerANTgine`` and ``third-party/``;
       ONNX Runtime's own texts in ``share/licenses/onnxruntime/``
   * - Windows MSI, NSIS, ZIP
     - ``share/licenses/AccelerANTgine/LICENSE`` (and the WiX license page)
     - ``THIRD-PARTY-NOTICES.txt`` under ``licenses/`` and ``licenses/third-party/``;
       ONNX Runtime's in ``licenses/onnxruntime/``
   * - Windows MSIX
     - ``LICENSE`` beside the executable
     - ``THIRD-PARTY-NOTICES.txt`` under ``licenses/`` and ``licenses/third-party/``, copied from the bundle
   * - Python wheel
     - ``kataglyphis_inference/licenses/LICENSE`` and the wheel's ``dist-info/licenses/LICENSE``
     - ``THIRD-PARTY-NOTICES.txt`` under ``kataglyphis_inference/licenses``

Each list gives, per component: name, version, SPDX license, homepage, the shipped files and the license
text paths, relative to the installation root. For a library under a GNU or Mozilla license, FFmpeg and
GStreamer among them, ``Source`` is the address of exactly the shipped version, with the folder of the
patches that the image build applies. The install stops without it. ``third-party-inventory.json`` beside it holds the same data for tools.

FFmpeg's Sources On Windows
---------------------------

Only the GPU packages carry FFmpeg, x264 and x265, in the image's GPL build. The image also holds their exact
source archives, build scripts and patches (`the FFmpeg source offer
<https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/consumer-image-contract.md#the-ffmpeg-source-offer>`_).
``Accelerant.BuildHooks.psm1`` uses it with the hub's functions:

- ``Complete-AccelerantReleaseBuild`` copies the license texts and the offer to ``licenses/ffmpeg-source/``, from where
  they reach the ZIP, the MSI and the MSIX.
- ``Assert-AccelerantBundle`` stops the build when a bundle with FFmpeg lacks a file of the offer. It then writes the
  sources to ``packages/source-offer/``, and ``release.yml`` attaches them to the release.

An image from before the offer has nothing to copy. The build then warns, and the workflow stops at the upload of the sources.
The Linux image has no such archive either, so the Linux packages name FFmpeg's sources in the list.

How The List Is Made
--------------------

``cmake/ThirdPartyNotices.cmake`` adds an install step that runs
the hub's ``third_party/ANTfrastructure/linux/scripts/06-packaging/third_party_notices_tree.py`` over the tree being installed, so every CPack generator,
the Flatpak and the Windows install proof get the list of exactly what they pack:

- **Inventory:** ``packaging/third-party/components.json`` names every component that is not a
  distribution package, with file-name patterns. The first matching entry wins, so specific patterns
  precede broad ones. Versions come from ANTfrastructure's ``versions.env`` where the image pins them.
- **License catalogue:** most entries give only an ``id``. Their name, license, addresses and texts come from
  ANTfrastructure's `native license catalogue
  <https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/native-license-catalogue.md>`_, which
  has them from the upstream files of the shipped versions. An entry for any other library gives its
  name, its SPDX expression and its texts itself.
- **Demo model:** if the package contains the DEIM-D-FINE-N ONNX model, its Apache-2.0 license
  and notice travel beside the model and are copied into the third-party notice directory.
  A missing or empty text fails staging.
- **Debian packages:** on Linux, a bundled library that the closure found in a Debian package's
  files is listed under that package, with its ``/usr/share/doc/<package>/copyright`` and every
  ``/usr/share/common-licenses`` text the copyright file cites. The lookup searches the closure's
  directories in the closure's order, the compiler's runtime directory first.
- **ONNX Runtime:** on Windows its ``LICENSE`` and ``ThirdPartyNotices.txt`` come from the image
  wheel whose DLL matches the shipped one (``Copy-OrtWheelLicenses``). On Linux
  ``scripts/packaging/stage_ort_texts.py`` first proves the bundled library is the chain build's,
  then takes the chain build's own ``licenses/`` (images built after ANTfrastructure ca303de0), else
  a byte-identical wheel (``stage-ort-wheel-licenses.py``), else, with a ``WARN`` line, the chain
  wheels of the same ONNX Runtime version, which must all carry the same texts. The chain C library
  and the chain wheel are separate builds of one checkout, so today's image needs the last case.
- **AMD's plugin module:** a Linux AMD package carries ``libmigraphx-ep.so``. Its inventory entry is a
  ``tree`` text: the image's whole ``licenses/`` directory beside the module (the plugin's own texts
  and those of every source its build links) and ``provenance.txt`` are copied into
  ``third-party/onnxruntime-ep-amdgpu/`` with their layout. ``cmake/CPackOptions.cmake`` names the
  plugin root (``accelerantgine_add_notice_text_root``); a package with the module and no such tree fails.
  ANTfrastructure has no helper for these texts yet, so the copy and its check are this repository's.
- **Rust crates:** ANTfrastructure's ``stage-cargo-licenses.py`` collects the original license files
  of ``kataglyphis_accel_bridge``'s Cargo graph offline. The reviewed policy is OxidANT's,
  ``third_party/OxidANT/packaging/cargo-license-policy.json``. The graph includes the build-time ``cxx``
  macro crates, so the list is conservative. Every build also runs the collector
  (``cmake/CargoLicenses.cmake``). A GPU, window, async or media crate fails it. So does a second
  ONNX engine. So does a graph over the reviewed budget.

**The step fails the install** when a shipped binary matches neither the project, the inventory nor
a Debian package, when a text is missing or empty, or when a version variable is undefined.

Linked code leaves no file of its own in a package, so the configure looks for it. It follows the link
libraries of the engine, its programs and the Python binding. It then takes their include folders under
``third_party/`` and in fetched sources. Each license file in or above such a folder needs a ``linked``
row, as spdlog and the fmt among its headers have. A new dependency therefore stops the configure until
it is in the inventory. A library linked without an include folder is not seen.

How The Packages Are Checked
----------------------------

- Linux: ``ci-release.sh`` installs the tree once more and checks that every ``.deb``,
  ``.tar.gz``, Flatpak and AppImage carries each text below its ``share/licenses``
  (ANTfrastructure's ``verify-package-licenses.sh``), and the project logo as the 256 px PNG and the
  scalable SVG icon, byte for byte against ``images/``. ``test-release-licenses.sh`` tests that check.
- Linux GPU candidates: ANTfrastructure's ``verify-gpu-packages.sh`` opens the tarball, the DEB and the
  AppImage. It compares every ONNX Runtime library with the image's wheel. For AMD it also compares the
  plugin module and its texts with the image's own.
- Windows: ANTfrastructure's build driver looks for every license text of the install tree in each ZIP, MSI and
  NSIS setup. This repository's hooks do the rest. They compare the bundle's ONNX Runtime texts with the image
  wheel's, and FFmpeg's source offer with the image's. They also look for the bundle's texts in the MSIX.
  ``PackageTexts.Tests.ps1`` tests them.
- ``scripts/linux/tests/test-third-party-notices.sh`` (lint-gates lane) runs the stager on
  synthetic Windows, Linux and wheel trees, and the check of linked code on a small project that links
  spdlog. It also fails when an entry repeats an answer of the license catalogue, or when a
  library under a GNU or Mozilla license is listed without the source of its version.
  ``ThirdPartyNoticesWiring.Tests.ps1`` checks the Windows and CMake wiring.

Known Gaps
----------

- **The Visual C++ runtime** is listed with a notice and the URL of Microsoft's terms; its license text
  does not travel along.
- **gst-plugins-rs** (``rswebrtc``, ``rsrtp``) is listed under MPL-2.0; the Rust crates it links
  statically are not itemized, because the image does not keep its Cargo license inventory.
- ``Build-PythonBindings.ps1`` stages a Windows Python package directory with every GStreamer DLL;
  that directory gets no notice list.
