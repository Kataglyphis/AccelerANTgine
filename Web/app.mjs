// The demo page: the staged ONNX Runtime Web and model, one picture or the camera, boxes drawn over the frame.
import { Detector } from './detector.mjs';

const status = document.querySelector('#status');
const view = document.querySelector('#view');
const file = document.querySelector('#file');
const camera = document.querySelector('#camera');
const context = view.getContext('2d', { willReadFrequently: true });

async function manifest(path) {
  const response = await fetch(path);
  if (!response.ok) throw new Error(`${path}: HTTP ${response.status}`);
  return response.json();
}

async function load() {
  const [ortManifest, models] = await Promise.all([manifest('ort/manifest.json'), manifest('models/manifest.json')]);
  const build = ortManifest.builds.find(({ build: name }) => name === 'cpu');
  const base = new URL(build.path, document.baseURI).href;
  const ort = await import(`${base}ort.wasm.min.mjs`);
  ort.env.wasm.wasmPaths = base;
  // Threads need SharedArrayBuffer, which a page has only with the COOP and COEP headers.
  if (!globalThis.crossOriginIsolated) ort.env.wasm.numThreads = 1;
  return Detector.create(ort, new URL(models.models[0].path, document.baseURI).href);
}

function draw(boxes) {
  const unit = Math.max(view.width, view.height) / 640;
  context.lineWidth = 2 * unit;
  context.font = `${14 * unit}px system-ui, sans-serif`;
  context.textBaseline = 'top';
  for (const { x, y, width, height, confidence, classId, className } of boxes) {
    const color = `hsl(${(classId * 47) % 360} 85% 35%)`;
    const label = `${className} ${Math.round(confidence * 100)}%`;
    context.strokeStyle = color;
    context.strokeRect(x, y, width, height);
    context.fillStyle = color;
    context.fillRect(x, y, context.measureText(label).width + 8 * unit, 18 * unit);
    context.fillStyle = 'white';
    context.fillText(label, x + 4 * unit, y + 2 * unit);
  }
}

async function show(detector, source, width, height) {
  if (view.width !== width || view.height !== height) Object.assign(view, { width, height });
  context.drawImage(source, 0, 0);
  const { boxes, inferenceMs } = await detector.detect(context.getImageData(0, 0, width, height));
  draw(boxes);
  status.textContent = `${boxes.length} found in ${Math.round(inferenceMs)} ms`;
}

function fail(error) {
  console.error(error);
  status.textContent = `Something went wrong: ${error.message}`;
}

function wire(detector) {
  let stream = null;
  let running = Promise.resolve();

  async function stop() {
    stream?.getTracks().forEach((track) => track.stop());
    stream = null;
    camera.textContent = 'Start camera';
    await running;
  }

  async function follow(active) {
    const video = Object.assign(document.createElement('video'), { srcObject: active, muted: true, playsInline: true });
    await video.play();
    while (stream === active) {
      await show(detector, video, video.videoWidth, video.videoHeight);
      await new Promise(requestAnimationFrame);
    }
  }

  // One action at a time: the controls are off while one starts or stops, the detector takes one frame at once.
  async function act(action) {
    file.disabled = camera.disabled = true;
    try {
      await action();
    } catch (error) {
      fail(error);
    } finally {
      file.disabled = camera.disabled = false;
    }
  }

  file.addEventListener('change', () => act(async () => {
    if (!file.files.length) return;
    await stop();
    const picture = await createImageBitmap(file.files[0]);
    await show(detector, picture, picture.width, picture.height);
  }));
  camera.addEventListener('click', () => act(async () => {
    if (stream) return stop();
    stream = await navigator.mediaDevices.getUserMedia({ video: { facingMode: 'environment' } });
    camera.textContent = 'Stop camera';
    running = follow(stream).catch((error) => { fail(error); stop(); });
  }));
  file.disabled = camera.disabled = false;
  status.textContent = 'Choose a picture or start the camera.';
}

load().then(wire).catch(fail);
