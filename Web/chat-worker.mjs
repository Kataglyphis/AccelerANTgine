// The demo's chat off the page's thread: OxidANT's Rust makes tokens of the words, the hub's loop runs the model on ONNX Runtime Web.
import { createSession, loadOrtWeb } from './javascript/ort-web-loader.mjs';
import * as gen from './javascript/ort-web-generate.mjs';
import { base, modelBytes, modelOf } from './site.mjs';
import { chatGenerate, loadChat } from './text/text-web-agent.mjs';
import startText, * as wasm from './text/kataglyphis_text_web.js';
import { serve } from './worker-calls.mjs';

let model = null;
let answering = null;

const turns = new MessageChannel();
// ONNX Runtime's CPU run gives the worker no turn of its own, so without this a stop would wait for the whole answer.
const nextTurn = () => new Promise((resolve) => {
  turns.port1.onmessage = resolve;
  turns.port2.postMessage(null);
});

function pausing(session) {
  const run = async (feeds) => {
    await nextTurn();
    return session.run(feeds);
  };
  return { inputNames: session.inputNames, outputNames: session.outputNames, run };
}

async function load(_, tell) {
  const { files: parts } = await modelOf('genai');
  const files = {};
  // The CPU build: the model's int8 kernels are the CPU's, and the detector keeps the GPU.
  const [loaded] = await Promise.all([loadOrtWeb({ base, build: 'cpu' }), startText(),
    ...parts.map(async (part) => { files[part.file] = await modelBytes(part, (arrived) => tell({ arrived })); })]);
  const file = async (name) => (files[name] ? new Response(files[name]) : new Response(null, { status: 404 }));
  const spec = gen.decoderSpec(await (await file('genai_config.json')).json());
  const chat = await loadChat(wasm, '', file);
  // The weights lie beside the graph, under the name the graph gives them.
  const externalData = Object.keys(files).filter((name) => name.startsWith(`${spec.filename}.`)).map((name) => ({ path: name, data: files[name] }));
  const options = { ...gen.sessionOptions(spec, loaded.provenance.provider), externalData };
  const session = await createSession(loaded, files[spec.filename], { options });
  model = { ort: loaded.ort, session: pausing(session), spec, chat };
  return {};
}

async function answer({ messages, options }, tell) {
  answering = new AbortController();
  const result = await chatGenerate({ gen, ...model, messages, options, signal: answering.signal, onText: (text) => tell({ text }) });
  return { result };
}

async function stop() {
  answering?.abort();
  return {};
}

serve({ load, answer, stop });
