WebAssembly
===========

The detector also runs in a browser, on the visitor's own machine. Two demos are online:

- `Stable <https://hardwareacceleratedai.jonasheinle.de/stable/app/>`__: the latest release, from ``main``.
- `Develop <https://hardwareacceleratedai.jonasheinle.de/develop/app/>`__: every push to ``develop`` that changes the demo.

What Runs In The Browser
------------------------

.. list-table::
   :header-rows: 1

   * - Part
     - Language
     - In the browser
   * - Preparing the frame, reading the boxes, class names
     - Rust
     - OxidANT's ``vision_core``, the crate the native library calls too
   * - The model
     - C++
     - ONNX Runtime Web from the family image, on WebGPU or the CPU
   * - Pictures and camera
     - JavaScript
     - The browser's own APIs, in ``Web/app.mjs``
   * - GStreamer, WebRTC streaming, the C API, the provider plugins
     - C++
     - Nothing: they need native libraries, devices and sockets a page does not have
   * - Text generation
     - Rust, C++
     - Not in this demo; OxidANT's ``text_web`` crate runs it in OmniAccelerANT

The Page
--------

``Web/`` is plain HTML, CSS and JavaScript modules: no framework, no package manager and no build step.

- **Design.** Colours, buttons, the sky compass and the Roboto font are the family's own files. The build copies them from
  the hub and its docs theme. ``Web/app.css`` holds the layout alone and names no colour. The page follows the browser's
  light or dark mode.
- **Languages.** English, German and French. The browser's language decides, and the menu at the top changes it. The menu
  writes ``?lang=fr`` into the address, so a link keeps its language and the page stores nothing.
- **Where the words are.** The HTML holds the English text, and ``Web/texts.mjs`` the German and French one by the
  ``data-text`` key, with the messages of the script. The names of the 80 object classes come from the hub's
  ``coco-classes.de.txt`` and ``coco-classes.fr.txt``. ``Test/web/texts.test.mjs`` fails when a language lacks a text.

A technical error, such as a failed download, stands in English inside the translated sentence.

Building C++ And Rust For WebAssembly
-------------------------------------

The two languages become **two modules** that JavaScript joins:

1. ``cargo build --target wasm32-unknown-unknown`` and ``wasm-bindgen`` make the Rust module.
   ``third_party/OxidANT/scripts/linux/vision-core-web.sh`` does both, then replays ModelANT's contract on the module.
2. Emscripten makes the C++ module. That is ONNX Runtime Web, which the image build compiles once for the whole family.
3. ``Web/detector-worker.mjs`` hands the Rust module's tensor to ONNX Runtime and the answer back to Rust.

None of this repository's own C++ is in the browser. What the detector computes is Rust, and what is left in ``Src/``
is GStreamer, sockets and native sessions.

One module with both languages would need Rust's ``wasm32-unknown-emscripten`` target and ``emcc`` as the linker. The
objects of the two Rust targets do not mix. Rust's LLVM, its exceptions and its threads would then have to
match Emscripten's on every update of either. It saves one copy of the tensor per frame, so nobody has tried it here.

Build And Check
---------------

.. code-block:: bash

   bash scripts/linux/run-in-container.sh bash scripts/linux/web-demo-site.sh develop build-web/develop

The folder must be new or empty. The script runs on amd64 only, as the image has ONNX Runtime Web's JavaScript there alone:

1. It builds and checks the Rust module.
2. It copies the page, the family's design files, ``ort-web-loader.mjs``, the object names, and ModelANT's sample picture.
3. It stages ONNX Runtime Web and the model of ``models/models.lock``, each under a path that holds its hash.
4. It collects the license texts of all of it, on one page.
5. It writes ``about.json``: the version, the commit, and the detector's settings from
   ``resources/configs/inference_config.toml``.
6. ``Test/web/demo.test.mjs`` opens the page in headless Chrome. The page must find the boxes that
   ``Test/golden/two_cats_cpu.json`` records for the native demo: scores to 0.001 and edges to half a pixel. It also
   opens the page as a German browser and changes the language.

A site that fails the last step is never published. To see it, serve ``build-web/develop`` with the two headers below.

CI has no GPU, so step 6 checks the CPU path and Chrome's simulated camera. On 2026-12-29 the page also gave the recorded
boxes through WebGPU, in Chrome on a Windows PC with an AMD card. A real camera, other browsers and phones are untested.

The Two Demos
-------------

.. list-table::
   :header-rows: 1

   * - Address
     - Published by
     - When
   * - ``/develop/app/``
     - ``web-demo.yml``
     - A push to ``develop`` that changes the page, a submodule, the model or the config. A PR with such a change only builds it
   * - ``/stable/app/``
     - The ``stable-demo`` job of ``release.yml``
     - After a release of ``main`` is out

Both go through the hub's ``build-docs.yml`` into a directory of their own. Each directory keeps its own upload
state, so no publication deletes another's files, and the docs site's neither.

Hosting
-------

The site has relative paths only, so it can move to any address. The camera and the file checks need HTTPS or
``localhost``. ONNX Runtime uses several threads only on a page with these headers, and one thread without them. The hub's
``.htaccess`` for isolated apps sets them:

.. code-block:: text

   Cross-Origin-Opener-Policy: same-origin
   Cross-Origin-Embedder-Policy: require-corp

The page takes WebGPU when the browser has a GPU adapter. The choice, its reason and the number of threads stand below
the controls, where a visitor can also force the CPU.
