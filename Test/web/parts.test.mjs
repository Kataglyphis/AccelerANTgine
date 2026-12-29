// The parts the page and its workers share, without a browser: the checked model file, and requests to a worker.
import assert from 'node:assert/strict';
import { createHash } from 'node:crypto';
import { afterEach, test } from 'node:test';
import { fetched, modelBytes } from '../../Web/site.mjs';
import { serve, startWorker } from '../../Web/worker-calls.mjs';

const real = { fetch: globalThis.fetch, Worker: globalThis.Worker, self: globalThis.self };
afterEach(() => Object.assign(globalThis, real));

const content = Uint8Array.from({ length: 100000 }, (_, i) => i % 251);
const entry = { file: 'model.onnx', path: 'models/ab/model.onnx', sha256: createHash('sha256').update(content).digest('hex') };

test('a model file arrives whole, and its parts are counted', async () => {
  globalThis.fetch = async () => new Response(content);
  let arrived = 0;
  assert.deepEqual(await modelBytes(entry, (length) => { arrived += length; }), content);
  assert.equal(arrived, content.length);
});

test('a model file that was cut off is refused by name', async () => {
  globalThis.fetch = async () => new Response(content.slice(0, 5000));
  await assert.rejects(modelBytes(entry), /model\.onnx arrived damaged/);
});

test('a missing file is an error with its path', async () => {
  globalThis.fetch = async () => new Response(null, { status: 404 });
  await assert.rejects(fetched('about.json'), /about\.json: HTTP 404/);
});

// A worker in the page's own thread: each side's messages reach the other one a moment later.
function wire(tasks) {
  const scope = {};
  globalThis.self = scope;
  serve(tasks);
  globalThis.Worker = class {
    constructor() { scope.postMessage = (data) => queueMicrotask(() => this.onmessage({ data })); globalThis.latest = this; }
    postMessage(data) { queueMicrotask(() => scope.onmessage({ data })); }
    terminate() { this.postMessage = () => {}; }
  };
  return startWorker('some-worker.mjs');
}

test('two requests at once each get their own news and answer', async () => {
  const release = {};
  const worker = wire({ wait: ({ name }, tell) => new Promise((resolve) => { release[name] = () => { tell(`${name} news`); resolve({ result: name }); }; }) });
  const news = { a: [], b: [] };
  const asked = ['a', 'b'].map((name) => worker.ask({ task: 'wait', name }, { onNews: (text) => news[name].push(text) }));
  await new Promise(setImmediate);
  release.b();
  release.a();
  assert.deepEqual(await Promise.all(asked), ['a', 'b']);
  assert.deepEqual(news, { a: ['a news'], b: ['b news'] });
});

test('a task that fails rejects its request with the reason', async () => {
  const worker = wire({ load: async () => { throw new Error('no such model'); } });
  await assert.rejects(worker.ask({ task: 'load' }), /no such model/);
});

test('a task that throws a bare number fails too', async () => {
  const worker = wire({ load: async () => { throw 1234567; } });
  await assert.rejects(worker.ask({ task: 'load' }), /1234567/);
});

test('a worker that does not load, or is closed, leaves no request waiting', async () => {
  const worker = wire({ load: () => new Promise(() => {}) });
  const first = worker.ask({ task: 'load' });
  globalThis.latest.onerror({ preventDefault() {} });
  await assert.rejects(first, /did not load/);
  const second = worker.ask({ task: 'load' });
  worker.close('The chat was closed');
  await assert.rejects(second, /The chat was closed/);
});
