// The built site's module and ONNX Runtime Web under Node, against the boxes the native demo recorded.
import assert from 'node:assert/strict';
import { readFile } from 'node:fs/promises';
import test from 'node:test';
import { pathToFileURL } from 'node:url';

const { WEB_SITE: site, WEB_FRAME: frameFile, WEB_GOLDEN: goldenFile } = process.env;
const root = pathToFileURL(`${site}/`);
const json = async (url) => JSON.parse(await readFile(url, 'utf8'));
const golden = await json(goldenFile);
const { width, height } = golden;

const build = (await json(new URL('ort/manifest.json', root))).builds.find(({ build: name }) => name === 'cpu');
const ort = await import(new URL(`${build.path}ort.wasm.min.mjs`, root));
ort.env.wasm.wasmPaths = new URL(build.path, root).href;
ort.env.wasm.numThreads = 1;
const { Detector } = await import(new URL('detector.mjs', root));
const model = await readFile(new URL((await json(new URL('models/manifest.json', root))).models[0].path, root));
const frame = { data: await readFile(frameFile), width, height };

test('the recorded photo gives the native boxes', async () => {
  const detector = await Detector.create(ort, model);
  const { boxes } = await detector.detect(frame);
  assert.equal(boxes.length, golden.detections.length);
  golden.detections.forEach((wanted, i) => {
    const { x, y, width: w, height: h, confidence, classId } = boxes[i];
    assert.equal(classId, wanted.class);
    assert.ok(Math.abs(confidence - wanted.score) < 1e-3, `score ${i}: ${confidence}, recorded ${wanted.score}`);
    [x, y, x + w, y + h].forEach((edge, side) => {
      assert.ok(Math.abs(edge - wanted.box[side]) < 0.5, `box ${i} side ${side}: ${edge}, recorded ${wanted.box[side]}`);
    });
  });
  assert.equal(boxes[0].className, 'cat');
});

test('a second frame while one runs, a short frame and an unknown layout are refused', async () => {
  const detector = await Detector.create(ort, model);
  const first = detector.detect(frame);
  await assert.rejects(detector.detect(frame), /already running/);
  await first;
  await assert.rejects(detector.detect({ ...frame, height: height + 1 }), /tightly packed/);
  await assert.rejects(detector.detect({ data: new Uint8Array(0), width: 0, height: 0 }), /InvalidInputShape/);
  await assert.rejects(Detector.create(ort, model, { outputLayout: 'nonsense' }), /Unknown output layout/);
});
