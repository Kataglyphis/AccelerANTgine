// The demo's detector off the page's thread: OxidANT's Rust prepares the frame and reads the boxes, ONNX Runtime Web runs the model.
import { createSession, loadOrtWeb } from './javascript/ort-web-loader.mjs';
import { base, modelBytes, modelOf } from './site.mjs';
import startVision, { Preprocessor, classNames, decodeLayout } from './vision/kataglyphis_vision_core_web.js';
import { serve } from './worker-calls.mjs';

let detector = null;

async function load({ settings, build }) {
  const [loaded, bytes] = await Promise.all([loadOrtWeb({ base, build }), modelOf('file').then((file) => modelBytes(file)), startVision()]);
  const session = await createSession(loaded, bytes);
  const pre = new Preprocessor(settings.input_width, settings.input_height, 'stretch');
  detector = { loaded, session, settings, pre, names: classNames() };
  const { provider, reason, reason_text: reasonText, threads, ort_version: version } = loaded.provenance;
  return { result: { provider, reason, reasonText, threads, version } };
}

function pixelsOf(image) {
  const context = new OffscreenCanvas(image.width, image.height).getContext('2d', { willReadFrequently: true });
  context.drawImage(image, 0, 0);
  return new Uint8Array(context.getImageData(0, 0, image.width, image.height).data.buffer);
}

async function detect({ image, confidence }) {
  const { loaded, session, settings, pre, names } = detector;
  const pixels = pixelsOf(image);
  const started = performance.now();
  const mapping = pre.run(pixels, 'RGBA', image.width, image.height, 0, 0);
  try {
    const input = new loaded.ort.Tensor('float32', pre.tensor, [1, 3, settings.input_height, settings.input_width]);
    const prepared = performance.now();
    const output = (await session.run({ [session.inputNames[0]]: input }))[session.outputNames[0]];
    const data = await output.getData();
    const inferred = performance.now();
    const rows = decodeLayout(Uint32Array.from(output.dims), data, settings.output_layout, confidence,
      settings.iou_threshold, mapping, names.length);
    const ms = { preprocess: prepared - started, inference: inferred - prepared, decode: performance.now() - inferred };
    const detections = [];
    for (let i = 0; i < rows.length; i += 6) {
      detections.push({ box: [...rows.slice(i, i + 4)], score: rows[i + 4], class: rows[i + 5], label: names[rows[i + 5]] });
    }
    // The frame goes back with its boxes, so the page draws both at once and the camera picture does not flicker.
    return { result: { image, detections, ms }, transfer: [image] };
  } finally {
    mapping.free();
  }
}

serve({ load, detect });
