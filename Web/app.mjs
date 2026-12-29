// The demo page: hands a picture or the camera to the detector's worker, and draws the boxes and the time each step took.
import { language } from './language.mjs';
import { MESSAGES, REASONS } from './texts.mjs';

const element = (id) => document.getElementById(id);
const [view, status, steps, sample, file, camera] = ['view', 'status', 'steps', 'sample', 'file', 'camera'].map(element);
const [confidence, backend, engine, found, sky] = ['confidence', 'backend', 'engine', 'found', 'sky'].map(element);
const context = view.getContext('2d');

let worker = null;
let asked = 0;
const waiting = new Map();
let about = null;
// What the page last showed and said, so another language can say it again.
let running = null;
let frame = null;
let told = () => '';
// The object names in the page's language, by class number; null for English, which the detector itself speaks.
let names = null;
// The picture on show, so a new threshold or backend runs on it again; null while the camera runs.
let picture = null;
let stream = null;
let following = Promise.resolve();

const say = (key, ...values) => MESSAGES[language][key](...values);

function tell(message) {
  told = message;
  status.textContent = told();
}

function showEngine() {
  if (!running) return;
  const { provider, reason, reasonText, threads, version } = running;
  engine.textContent = say('because', say(`on-${provider}`, version, threads), REASONS[language]?.[reason] ?? reasonText);
}

function showCamera() {
  camera.textContent = say(stream ? 'stop-camera' : 'start-camera');
}

async function fetched(address, options) {
  const response = await fetch(address, options);
  if (!response.ok) throw new Error(`${address}: HTTP ${response.status}`);
  return response;
}

async function loadNames() {
  names = language === 'en' ? null : (await (await fetched(`names/coco-classes.${language}.txt`)).text()).split('\n');
}

const nameOf = (detection) => names?.[detection.class] || detection.label;
const namesOf = (detections) => detections.map(nameOf).join(', ');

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
  tell(() => say('loading'));
  running = await ask({ task: 'load', settings: about.detector, build: build || null });
  showEngine();
  tell(() => say('ready'));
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
  for (const detection of detections) {
    const { box: [x, top], score, class: classId } = detection;
    const text = `${nameOf(detection)} ${percent(score)}`;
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
  found.replaceChildren(...detections.map((detection) => {
    const row = document.createElement('tr');
    const swatch = Object.assign(document.createElement('span'), { className: 'swatch' });
    swatch.style.background = colorOf(detection.class);
    row.insertCell().append(swatch, nameOf(detection));
    row.insertCell().append(percent(detection.score));
    return row;
  }));
}

function showSteps(ms) {
  for (const [step, value] of Object.entries(ms)) {
    const item = element(step);
    item.style.setProperty('--share', value);
    item.querySelector('output').textContent = `${value.toLocaleString(language, { minimumFractionDigits: 1, maximumFractionDigits: 1 })} ms`;
  }
  steps.hidden = false;
}

function paint({ image, detections, ms }) {
  if (view.width !== image.width || view.height !== image.height) Object.assign(view, { width: image.width, height: image.height });
  context.drawImage(image, 0, 0);
  drawBoxes(detections);
  listFound(detections);
  showSteps(ms);
  view.ariaLabel = say('shown', detections.length, namesOf(detections));
}

async function show(source) {
  const next = await detect(source);
  frame?.image.close();
  frame = next;
  sky.hidden = true;
  paint(frame);
  const { detections } = next;
  tell(() => say(detections.length ? 'found' : 'nothing', detections.length, namesOf(detections)));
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
  showCamera();
  await following;
}

async function startCamera() {
  stream = await navigator.mediaDevices.getUserMedia({ video: { facingMode: 'environment' } });
  picture = null;
  showCamera();
  following = follow(stream).catch((error) => { stopCamera(); fail(error); });
}

function fail(error) {
  tell(() => say('failed', error.message));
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

const fetchSample = async () => (await fetched('sample/two_cats.jpg')).blob();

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
document.addEventListener('languagechange', () => act(async () => {
  await loadNames();
  showEngine();
  showCamera();
  if (frame) paint(frame);
  tell(told);
}));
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

showCamera();
act(async () => {
  about = await (await fetched('about.json', { cache: 'no-cache' })).json();
  element('build').textContent = `${about.version} · ${about.channel} · ${about.commit}`;
  confidence.value = about.detector.confidence_threshold;
  showConfidence();
  await loadNames();
  await startDetector(backend.value);
});
