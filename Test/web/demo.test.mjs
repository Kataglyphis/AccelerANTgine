// The built demo in headless Chrome, served as the site serves it: it must find the boxes the native demo recorded.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import { createServer } from 'node:http';
import { createRequire } from 'node:module';
import path from 'node:path';
import { after, before, test } from 'node:test';

const { WEB_DEMO_APP: app, ANTFRASTRUCTURE_DIR: hub } = process.env;
const { findChrome, launch, sleep } = createRequire(import.meta.url)(path.resolve(hub, 'linux/scripts/check-docs-sidebars.js'));
const golden = JSON.parse(readFileSync('Test/golden/two_cats_cpu.json', 'utf8'));
// The PNG, as the golden suite reads it: a JPEG's pixels differ from decoder to decoder.
const photo = readFileSync('third_party/ModelANT/contracts/fixtures/two_cats.png').toString('base64');
const TYPES = { '.html': 'text/html', '.css': 'text/css', '.js': 'text/javascript', '.mjs': 'text/javascript',
  '.json': 'application/json', '.wasm': 'application/wasm', '.jpg': 'image/jpeg', '.svg': 'image/svg+xml', '.woff2': 'font/woff2' };
// The chat model's answer without chance, token by token, as ModelANT recorded it with the native engine.
const recorded = JSON.parse(readFileSync('third_party/ModelANT/contracts/text-generation-v1.json', 'utf8')).cases
  .find((item) => item.model === 'smollm2_135m_instruct-web' && item.name === 'capital-of-france');
const errors = [];
const served = [];
const hosts = new Set();
let server;
let browser;

// The two headers the hub's .htaccess gives an isolated app; ONNX Runtime Web has threads only with them.
function answer(request, response) {
  const { pathname } = new URL(request.url, 'http://x');
  served.push(pathname);
  const file = path.join(app, decodeURIComponent(pathname.endsWith('/') ? `${pathname}index.html` : pathname));
  try {
    const body = readFileSync(file);
    response.writeHead(200, { 'Content-Type': TYPES[path.extname(file)] ?? 'application/octet-stream',
      'Cross-Origin-Opener-Policy': 'same-origin', 'Cross-Origin-Embedder-Policy': 'require-corp' }).end(body);
  } catch {
    response.writeHead(404).end();
  }
}

const described = (details) => details.exception?.description ?? details.text;

function onEvent({ method, params }) {
  if (method === 'Runtime.exceptionThrown') errors.push(described(params.exceptionDetails));
  if (method === 'Runtime.consoleAPICalled' && params.type === 'error') errors.push(params.args.map((a) => a.value ?? a.description).join(' '));
  if (method === 'Network.requestWillBeSent' && /^https?:/.test(params.request.url)) hosts.add(new URL(params.request.url).host);
  if (method === 'Network.responseReceived' && params.response.status >= 400) errors.push(`HTTP ${params.response.status}: ${params.response.url}`);
}

async function run(expression) {
  const { result } = await browser.send('Runtime.evaluate', { expression, awaitPromise: true, returnByValue: true }, 120000);
  if (result.exceptionDetails) throw new Error(described(result.exceptionDetails));
  return result.result.value;
}

const text = (selector) => run(`document.querySelector('${selector}').textContent`);

async function until(expression, what) {
  for (let i = 0; i < 600; i++) {
    if (await run(expression)) return;
    await sleep(100);
  }
  assert.fail(`${what}; the page says: ${await text('#status')}`);
}

const idle = "document.querySelector('#sample')?.disabled === false";
const rows = "document.querySelectorAll('#found tr').length";
const detect = (bytes) => run(`self.kataglyphisLiveCheck({ task: 'detect', image: ${bytes} })`);

// The page as a browser with these languages opens it.
async function open(languages) {
  const { result: { userAgent } } = await browser.send('Browser.getVersion');
  await browser.send('Emulation.setUserAgentOverride', { userAgent, acceptLanguage: languages });
  await browser.send('Page.navigate', { url: 'about:blank' });
  await browser.send('Page.navigate', { url: `http://127.0.0.1:${server.address().port}/` });
  await until(idle, 'the detector never got ready');
}

before(async () => {
  server = createServer(answer);
  await new Promise((resolve) => server.listen(0, '127.0.0.1', resolve));
  browser = await launch(findChrome(), ['--disable-gpu', '--use-fake-device-for-media-stream', '--use-fake-ui-for-media-stream'], onEvent);
  await browser.send('Network.enable');
  await open('en-US');
});

after(async () => {
  await browser?.close();
  server?.close();
});

test('the page runs ONNX Runtime on several threads', async () => {
  assert.equal(await run('self.crossOriginIsolated'), true);
  assert.match(await text('#engine'), /runs on the CPU, [2-9] threads/);
});

test('the photo gives the boxes the native demo recorded', async () => {
  const { detections } = await detect(`Uint8Array.from(atob('${photo}'), (c) => c.charCodeAt(0))`);
  assert.deepEqual(detections.map((d) => d.class), golden.detections.map((d) => d.class));
  golden.detections.forEach((wanted, i) => {
    const { score, box } = detections[i];
    assert.ok(Math.abs(score - wanted.score) < 1e-3, `score ${i}: ${score}, recorded ${wanted.score}`);
    wanted.box.forEach((edge, side) => {
      assert.ok(Math.abs(box[side] - edge) < 0.5, `box ${i} side ${side}: ${box[side]}, recorded ${edge}`);
    });
  });
  assert.equal(detections[0].label, 'cat');
});

test('the sample button shows the cats, and a higher minimum confidence shows fewer', async () => {
  await run("document.querySelector('#sample').click()");
  await until(`${idle} && ${rows} > 1`, 'the sample gave no rows');
  assert.match(await text('#found tr'), /^cat/);
  assert.equal(await run("document.querySelector('#steps').hidden"), false);
  await run("Object.assign(document.querySelector('#confidence'), { value: 0.8 }).dispatchEvent(new Event('change'))");
  await until(`${idle} && ${rows} === 1`, 'the minimum confidence changed nothing');
});

test('a file that is no picture is refused, and the page goes on', async () => {
  await assert.rejects(detect('new Uint8Array([1, 2, 3])'), /decode/);
  await run("document.querySelector('#sample').click()");
  await until(`${idle} && document.querySelector('#status').textContent === '1 found: cat'`, 'the page did not recover');
});

test('the camera runs until it is stopped', async () => {
  const camera = "document.querySelector('#camera')";
  await run(`${camera}.click()`);
  // Chrome's simulated camera is 640 wide, the sample picture is not.
  await until(`${idle} && document.querySelector('#view').width === 640`, 'no camera frame arrived');
  assert.equal(await text('#camera'), 'Stop camera');
  await run(`${camera}.click()`);
  await until(`${idle} && ${camera}.textContent === 'Start camera'`, 'the camera did not stop');
});

test('a German browser gets the page in German, the object names too', async () => {
  await open('de-AT,de');
  assert.equal(await run('document.documentElement.lang'), 'de');
  assert.equal(await text('#sample'), 'Beispielbild ausprobieren');
  assert.match(await text('#engine'), /läuft auf der CPU, [2-9] Threads: /);
  await run("document.querySelector('#sample').click()");
  await until(`${idle} && ${rows} > 1`, 'the sample gave no rows');
  assert.match(await text('#status'), /^\d gefunden: Katze, /);
  assert.match(await text('#inference output'), /^[\d.]+,\d ms$/);
});

test('the menu changes the language of what is on show and of the address', async () => {
  await run("Object.assign(document.querySelector('#language'), { value: 'fr' }).dispatchEvent(new Event('change'))");
  await until(`${idle} && document.querySelector('#found tr').textContent.startsWith('chat')`, 'the names stayed German');
  assert.equal(await text('#camera'), 'Démarrer la caméra');
  assert.equal(await run("new URL(location).searchParams.get('lang')"), 'fr');
  assert.match(await run("document.querySelector('footer a').href"), /lang=fr$/);
  await run("Object.assign(document.querySelector('#language'), { value: 'en' }).dispatchEvent(new Event('change'))");
  await until(`${idle} && document.querySelector('#found tr').textContent.startsWith('cat')`, 'the names stayed French');
  assert.equal(await text('#sample'), 'Try the sample picture');
});

test('the last camera frame speaks the new language too', async () => {
  await run("document.querySelector('#camera').click()");
  await until(`${idle} && document.querySelector('#view').width === 640`, 'no camera frame arrived');
  await run("document.querySelector('#camera').click()");
  await until(`${idle} && document.querySelector('#camera').textContent === 'Start camera'`, 'the camera did not stop');
  await run("Object.assign(document.querySelector('#language'), { value: 'de' }).dispatchEvent(new Event('change'))");
  await until(`${idle} && document.querySelector('#view').ariaLabel.startsWith('Das Bild mit ')`, 'the picture is still described in English');
  assert.match(await text('#status'), /^(Nichts gefunden|\d+ gefunden: )/);
});

const chatRequests = () => served.filter((name) => name.includes('/smollm2')).length;
const lines = "document.querySelectorAll('#talk li').length";
const chatSays = "document.querySelector('#chat-status').textContent";
const askChat = (question) => run(`document.querySelector('#question').value = ${JSON.stringify(question)}; document.querySelector('#chat-form').requestSubmit()`);

test('the chat says its size and loads nothing before the visitor asks for it', async () => {
  await open('en-US');
  await until("document.querySelector('#chat-load').disabled === false", 'the chat cannot be loaded');
  assert.match(await text('#chat-load'), /^Load the chat \(1\d\d MB\)$/);
  assert.equal(chatRequests(), 0);
});

test("the chat's worker gives the tokens the native engine recorded", async () => {
  const { messages, max_new_tokens: budget, must_contain: word, expected_ids: ids } = recorded;
  const request = JSON.stringify({ task: 'answer', messages, options: { max_new_tokens: budget, temperature: 0 } });
  const reply = await run(`(async () => {
    const worker = (await import('./worker-calls.mjs')).startWorker('chat-worker.mjs');
    let streamed = '';
    await worker.ask({ task: 'load' });
    const reply = await worker.ask(${request}, { onNews: ({ text }) => { streamed += text; } });
    worker.close('done');
    return { ...reply, streamed };
  })()`);
  assert.deepEqual(reply.ids, ids);
  assert.ok(reply.text.includes(word), reply.text);
  assert.equal(reply.streamed, reply.text);
});

test('the chat answers in the page, stops when told to and starts anew', async () => {
  await run("document.querySelector('#chat-load').click()");
  await until("document.querySelector('#chat-room').hidden === false", 'the chat did not load');
  assert.deepEqual(await run("['chat-load', 'chat-progress', 'question'].map((id) => document.getElementById(id).checkVisibility())"), [false, false, true]);
  await askChat('What do cats eat?');
  await until(`/^(\\d+ tokens, \\d+ per second on the CPU|Cut off after 256 tokens.*)$/.test(${chatSays})`, 'the answer did not end');
  assert.equal(await run(lines), 2);
  assert.match(await text('#talk .asked'), /^What do cats eat\?$/);
  assert.match(await text('#talk .answered'), /[a-z]{2}/);
  await askChat('Tell me a very long story about a dog.');
  await until("document.querySelector('#talk li:last-child').textContent.length > 5", 'the second answer did not start');
  await run("document.querySelector('#chat-stop').click()");
  await until(`${chatSays} === 'Stopped'`, 'the answer went on');
  assert.equal(await run(lines), 4);
  await run("document.querySelector('#chat-new').click()");
  assert.equal(await run(lines), 0);
});

test('the chat speaks the page\'s language around the English answers', async () => {
  await run("Object.assign(document.querySelector('#language'), { value: 'de' }).dispatchEvent(new Event('change'))");
  assert.equal(await run(chatSays), 'Der Chat ist bereit.');
  assert.equal(await text('#chat-send'), 'Fragen');
});

test('the brand font is the site\'s own', async () => {
  assert.equal(await run("document.fonts.ready.then(() => [...document.fonts].some((font) => font.family.includes('Roboto') && font.status === 'loaded'))"), true);
});

test('nothing failed on the way, and no other host was asked', () => {
  assert.deepEqual(errors, []);
  assert.equal(hosts.size, 1);
});
