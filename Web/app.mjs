// The demo page: hands a picture or the camera to the detector's worker, and draws the boxes and the time each step took.
const element = (id) => document.getElementById(id);
const [view, status, steps, sample, file, camera] = ['view', 'status', 'steps', 'sample', 'file', 'camera'].map(element);
const [confidence, backend, engine, found] = ['confidence', 'backend', 'engine', 'found'].map(element);
const context = view.getContext('2d');
const PROVIDERS = { webgpu: 'the GPU through WebGPU', wasm: 'the CPU' };

let worker = null;
let asked = 0;
const waiting = new Map();
let about = null;
// The picture on show, so a new threshold or backend runs on it again; null while the camera runs.
let picture = null;
let stream = null;
let following = Promise.resolve();

function ask(request, transfer = []) {
  return new Promise((resolve, reject) => {
    waiting.set(++asked, { resolve, reject });
    worker.postMessage({ id: asked, ...request }, transfer);
  });
}

function dropWaiting(message) {
  for (const { reject } of waiting.values()) reject(new Error(message));
  waiting.clear();
}

async function startDetector(build) {
  worker?.terminate();
  dropWaiting('The detector was restarted');
  worker = new Worker(new URL('detector-worker.mjs', import.meta.url), { type: 'module' });
  worker.onmessage = ({ data: { id, result, error } }) => {
    const { resolve, reject } = waiting.get(id);
    waiting.delete(id);
    if (error === undefined) resolve(result); else reject(new Error(error));
  };
  // A module the worker cannot load answers no request; without this the page would wait for ever.
  worker.onerror = (event) => { event.preventDefault(); dropWaiting('a part of this page did not load; reload it'); };
  status.textContent = 'Loading the detector…';
  const { provider, reason, threads, version } = await ask({ task: 'load', settings: about.detector, build: build || null });
  const cores = provider === 'wasm' ? `, ${threads} ${threads === 1 ? 'thread' : 'threads'}` : '';
  engine.textContent = `ONNX Runtime ${version} runs on ${PROVIDERS[provider]}${cores}: ${reason}.`;
  status.textContent = 'Choose a picture, try the sample or start the camera.';
}

const toImage = (source) => createImageBitmap(source, { premultiplyAlpha: 'none', colorSpaceConversion: 'none' });

async function detect(source) {
  const image = await toImage(source);
  return ask({ task: 'detect', image, confidence: confidence.valueAsNumber }, [image]);
}

const colorOf = (classId) => `hsl(${(classId * 47) % 360} 75% 32%)`;
const percent = (score) => `${Math.round(score * 100)} %`;

function drawBoxes(detections) {
  const unit = Math.max(view.width, view.height) / 640;
  Object.assign(context, { lineWidth: 2.5 * unit, font: `500 ${14 * unit}px Roboto, system-ui, sans-serif`, textBaseline: 'top' });
  for (const { box: [x1, y1, x2, y2], class: classId } of detections) {
    context.strokeStyle = colorOf(classId);
    context.strokeRect(x1, y1, x2 - x1, y2 - y1);
  }
  const height = 19 * unit;
  const labels = [];
  for (const { box: [x, top], score, class: classId, label } of detections) {
    const text = `${label} ${percent(score)}`;
    const width = context.measureText(text).width + 8 * unit;
    let y = top;
    // The same sum as the move below: a difference can round to just under the height, and the search would never end.
    const covered = (other) => x < other.x + other.width && other.x < x + width && y < other.y + height && other.y < y + height;
    // Boxes often share a corner, so a label moves below the ones it would cover.
    for (let other = labels.find(covered); other; other = labels.find(covered)) y = other.y + height;
    labels.push({ x, y, width });
    context.fillStyle = colorOf(classId);
    context.fillRect(x, y, width, height);
    context.fillStyle = 'white';
    context.fillText(text, x + 4 * unit, y + 3 * unit);
  }
}

function listFound(detections) {
  found.replaceChildren(...detections.map(({ score, class: classId, label }) => {
    const row = document.createElement('tr');
    const swatch = Object.assign(document.createElement('span'), { className: 'swatch' });
    swatch.style.background = colorOf(classId);
    row.insertCell().append(swatch, label);
    row.insertCell().append(percent(score));
    return row;
  }));
}

function showSteps(ms) {
  for (const [step, value] of Object.entries(ms)) {
    const item = element(step);
    item.style.setProperty('--share', value);
    item.querySelector('output').textContent = `${value.toFixed(1)} ms`;
  }
  steps.hidden = false;
}

async function show(source) {
  const { image, detections, ms } = await detect(source);
  if (view.width !== image.width || view.height !== image.height) Object.assign(view, { width: image.width, height: image.height });
  context.drawImage(image, 0, 0);
  image.close();
  drawBoxes(detections);
  listFound(detections);
  showSteps(ms);
  const names = detections.map(({ label }) => label).join(', ') || 'nothing';
  status.textContent = `${detections.length} found: ${names}`;
  view.setAttribute('aria-label', `The picture with ${detections.length} detections: ${names}`);
}

async function follow(active) {
  const video = Object.assign(document.createElement('video'), { srcObject: active, muted: true, playsInline: true });
  await video.play();
  while (stream === active) {
    await show(video);
    await new Promise(requestAnimationFrame);
  }
}

async function stopCamera() {
  stream?.getTracks().forEach((track) => track.stop());
  stream = null;
  camera.textContent = 'Start camera';
  await following;
}

async function startCamera() {
  stream = await navigator.mediaDevices.getUserMedia({ video: { facingMode: 'environment' } });
  picture = null;
  camera.textContent = 'Stop camera';
  following = follow(stream).catch((error) => { stopCamera(); fail(error); });
}

function fail(error) {
  status.textContent = `That did not work: ${error.message}`;
}

// One action after another, the controls off meanwhile: a second one would race the first for the worker and the canvas.
let last = Promise.resolve();
function act(action) {
  last = last.then(async () => {
    const controls = [sample, file, camera, backend];
    for (const control of controls) control.disabled = true;
    try {
      await action();
    } catch (error) {
      fail(error);
    } finally {
      for (const control of controls) control.disabled = false;
    }
  });
  return last;
}

async function open(source) {
  await stopCamera();
  picture = source;
  await show(picture);
}

async function fetchSample() {
  const response = await fetch('sample/two_cats.jpg');
  if (!response.ok) throw new Error(`the sample picture did not load (HTTP ${response.status})`);
  return response.blob();
}

function showConfidence() {
  element('confidence-value').textContent = percent(confidence.valueAsNumber);
}

sample.addEventListener('click', () => act(async () => open(await fetchSample())));
file.addEventListener('change', () => act(async () => {
  const [chosen] = file.files;
  // Emptied, so choosing the same file again is a change too.
  file.value = '';
  if (chosen) await open(chosen);
}));
camera.addEventListener('click', () => act(() => (stream ? stopCamera() : startCamera())));
confidence.addEventListener('input', showConfidence);
// The camera's next frame reads the new value by itself.
confidence.addEventListener('change', () => act(async () => { if (picture) await show(picture); }));
backend.addEventListener('change', () => act(async () => {
  await stopCamera();
  await startDetector(backend.value);
  if (picture) await show(picture);
}));

// The family's inference hook, which the browser test drives: an image file's bytes in, its detections out.
self.kataglyphisLiveCheck = async ({ image }) => {
  await last;
  const { detections } = await detect(new Blob([image]));
  return { detections };
};

act(async () => {
  const response = await fetch('about.json', { cache: 'no-cache' });
  if (!response.ok) throw new Error(`about.json: HTTP ${response.status}`);
  about = await response.json();
  element('build').textContent = `${about.version}, ${about.channel} at ${about.commit}`;
  confidence.value = about.detector.confidence_threshold;
  showConfidence();
  await startDetector(backend.value);
});
