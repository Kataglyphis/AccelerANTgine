WebAssembly
===========

The detector also runs in a browser, on the visitor's own machine. ``Web/`` builds its C++ with
`Emscripten <https://github.com/emscripten-core/emscripten>`__. The model runs on the family's own
ONNX Runtime Web.

What runs in the browser
------------------------

.. list-table::
   :header-rows: 1

   * - Part
     - In the browser
   * - Preprocessing, decoding, suppression, class names
     - ``Src/yolo_math.cpp``, the same file the library compiles
   * - Inference
     - The image's ONNX Runtime Web, on the CPU
   * - Camera and pictures
     - The browser's own APIs, in ``Web/app.mjs``
   * - GStreamer, WebRTC streaming, the C API, text generation, GPU providers, the Rust crate
     - Not built

GStreamer and the engine's provider plugins need native libraries, which a browser cannot load. So
under Emscripten the root ``CMakeLists.txt`` adds ``Web/`` and returns. No native target changes.

Build and test
--------------

.. code-block:: bash

   bash scripts/linux/run-in-container.sh bash scripts/linux/ci-web.sh
   python3 -m http.server -d build-web/site

The script runs on amd64 only, as the hub pins no other emsdk archives. It does four things:

1. It installs the emsdk that the hub pins for ONNX Runtime Web into ``.cache/emsdk``.
2. It builds the ``web-release`` preset into ``build-web/site``.
3. It stages ONNX Runtime Web and the model of ``models/models.lock`` there, with their licenses.
4. It runs ``Test/web/golden.test.mjs`` under Node. The module must find the boxes that
   ``Test/golden/two_cats_cpu.json`` records for the native demo.

Step 3 needs an image whose ONNX Runtime Web receipt has schema 3, the hub's format since 2026-12-07.
With an older image the script stops there with ``ORT-WEB-STAGE FAIL``: the module is built, but the
site is incomplete and untested.

No CI lane runs the script yet.

Hosting
-------

``build-web/site`` is a static site with relative paths, so any web server can host it. The camera
needs HTTPS or ``localhost``. ONNX Runtime Web uses several threads only on a page served with these
headers, and one thread otherwise:

.. code-block:: text

   Cross-Origin-Opener-Policy: same-origin
   Cross-Origin-Embedder-Policy: require-corp

Measured
--------

On 2026-12-17, headless Chrome on one Windows PC ran the demo page with ONNX Runtime 1.31.1. The
picture is ModelANT's ``two_cats.png``; the camera is Chrome's simulated one at 640x480.

.. list-table::
   :header-rows: 1

   * - Page
     - Inference, picture
     - Camera
   * - Without the headers, one thread
     - 501 ms
     - 2.2 frames/s
   * - With the headers, several threads
     - 187 ms
     - 5.2 frames/s

The module itself is 35 KB. ONNX Runtime's CPU build adds 4.6 MB, and the model comes on top. These
runs took ONNX Runtime Web from the image by hand, as its receipt still had schema 2. A real camera,
other browsers and phones are untested.

Use it from JavaScript
----------------------

.. code-block:: javascript

   import { Detector } from './detector.mjs';

   const detector = await Detector.create(ort, modelUrl);
   const { boxes, inferenceMs } = await detector.detect(imageData);

``ort`` is the imported ONNX Runtime Web module. A box has ``x``, ``y``, ``width``, ``height``,
``confidence``, ``classId`` and ``className``, in the frame's pixels. The options of ``create`` are
``size``, ``outputLayout``, ``letterbox``, ``confidence`` and ``iou``; they default to the values of
``resources/configs/inference_config.toml``. ONNX Runtime Web does not expose the model's metadata,
so ``outputLayout`` has no ``auto``. A detector takes one frame at a time and refuses a second.
