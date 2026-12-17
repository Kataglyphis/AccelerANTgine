// One detector: AccelerANTgine's C++ around an ONNX Runtime Web session. The defaults are inference_config.toml's.
import createAccelerantgine from './accelerantgine.mjs';

function check(error, step) {
  if (error) throw new Error(`${step} failed: ${error}`);
}

export class Detector {
  #ort;
  #core;
  #session;
  #size;
  #busy = false;

  constructor(ort, core, session, size) {
    this.#ort = ort;
    this.#core = core;
    this.#session = session;
    this.#size = size;
  }

  // `ort` is the imported ONNX Runtime Web module, `model` a URL or the model's bytes.
  static async create(ort, model, {
    size = [640, 640], outputLayout = 'xyxy_score_class', letterbox = false, confidence = 0.25, iou = 0.45,
  } = {}) {
    const [module, session] = await Promise.all([
      createAccelerantgine(),
      ort.InferenceSession.create(model, { executionProviders: ['wasm'] }),
    ]);
    if (!session.inputNames.includes('images')) throw new Error('The detector model has no input named images');
    const core = new module.DetectorCore(...size);
    if (!core.setOutputLayout(outputLayout)) throw new Error(`Unknown output layout ${outputLayout}`);
    core.setLetterbox(letterbox);
    core.setThresholds(confidence, iou);
    return new Detector(ort, core, session, size);
  }

  // Takes an ImageData or any { data, width, height } of RGBA bytes; boxes are in that frame's pixels.
  async detect({ data, width, height }) {
    if (this.#busy) throw new Error('A detection is already running');
    if (data.length !== width * height * 4) throw new Error('The frame is not tightly packed RGBA');
    this.#busy = true;
    try {
      const core = this.#core;
      core.frame(width, height).set(data);
      check(core.preprocess(), 'Preprocessing');
      const [inputWidth, inputHeight] = this.#size;
      const images = new this.#ort.Tensor('float32', core.input(), [1, 3, inputHeight, inputWidth]);
      const started = performance.now();
      const outputs = await this.#session.run({ images });
      const inferenceMs = performance.now() - started;
      const output = outputs[this.#session.outputNames[0]];
      if (output.type !== 'float32' || output.dims.length !== 3 || output.dims[0] !== 1) {
        throw new Error(`The model's output is ${output.type} [${output.dims}], not float32 [1, rows, values]`);
      }
      core.output(output.dims[1], output.dims[2]).set(output.data);
      check(core.decode(), 'Decoding');
      return { boxes: core.boxes(), inferenceMs };
    } finally {
      this.#busy = false;
    }
  }
}
