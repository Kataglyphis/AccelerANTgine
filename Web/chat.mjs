// The demo's chat: nothing loads before the visitor asks for it, then a worker of its own answers.
import { language, say } from './language.mjs';
import { modelOf } from './site.mjs';
import { startWorker } from './worker-calls.mjs';

const element = (id) => document.getElementById(id);
const [open, progress, room, talk, form, question] = ['chat-load', 'chat-progress', 'chat-room', 'talk', 'chat-form', 'question'].map(element);
const [send, halt, fresh, status] = ['chat-send', 'chat-stop', 'chat-new', 'chat-status'].map(element);
// The values OmniAccelerANT's chat uses for this model.
const OPTIONS = { max_new_tokens: 256, temperature: 0.7, top_p: 0.9, top_k: 50 };
// A small model gains nothing from more, and each earlier line makes the wait for the first word longer.
const REMEMBERED = 9;

let messages = [];
let worker = null;
let size = 0;
let told = () => '';

const megabytes = (bytes) => `${Math.round(bytes / 1e6).toLocaleString(language)} MB`;

function tell(message) {
  told = message;
  status.textContent = told();
}

function showOpen() {
  if (size) open.textContent = say('chat-load', megabytes(size));
}

function line(className, text) {
  const item = Object.assign(document.createElement('li'), { className, textContent: text, lang: 'en' });
  talk.append(item);
  return item;
}

function setBusy(busy) {
  for (const control of [send, fresh]) control.disabled = busy;
  halt.disabled = !busy;
  // A screen reader waits for the whole answer instead of reading every token.
  talk.ariaBusy = busy;
}

const fail = (error) => tell(() => say('failed', error.message));

async function load() {
  open.disabled = true;
  Object.assign(progress, { max: size, value: 0, hidden: false });
  worker = startWorker('chat-worker.mjs');
  tell(() => say('chat-loading', megabytes(size)));
  try {
    await worker.ask({ task: 'load' }, { onNews: ({ arrived }) => {
      progress.value += arrived;
      if (progress.value === size) tell(() => say('chat-starting'));
    } });
  } catch (error) {
    worker.close('The chat did not load');
    open.disabled = false;
    fail(error);
    return;
  } finally {
    progress.hidden = true;
  }
  open.hidden = true;
  room.hidden = false;
  tell(() => say('chat-ready'));
  question.focus();
}

async function answer(asked) {
  const before = messages;
  messages = [...messages, { role: 'user', content: asked }].slice(-REMEMBERED);
  const lines = [line('asked', asked), line('answered', '')];
  setBusy(true);
  tell(() => say('chat-writing'));
  try {
    const reply = await worker.ask({ task: 'answer', messages, options: OPTIONS }, { onNews: ({ text }) => { lines[1].textContent += text; } });
    messages = [...messages, { role: 'assistant', content: reply.text }];
    const speed = () => (reply.decode_tokens_per_s ?? 0).toLocaleString(language, { maximumFractionDigits: 0 });
    tell(() => say(`ended-${reply.finish_reason}`, reply.completion_tokens, speed()));
  } catch (error) {
    messages = before;
    for (const item of lines) item.remove();
    question.value = asked;
    fail(error);
  } finally {
    setBusy(false);
  }
}

open.addEventListener('click', load);
form.addEventListener('submit', (event) => {
  event.preventDefault();
  const asked = question.value.trim();
  if (!asked || send.disabled) return;
  question.value = '';
  answer(asked);
});
halt.addEventListener('click', () => worker.ask({ task: 'stop' }));
fresh.addEventListener('click', () => {
  messages = [];
  talk.replaceChildren();
  tell(() => say('chat-ready'));
  question.focus();
});
document.addEventListener('languagechange', () => {
  showOpen();
  tell(told);
});

element('chat-memory').hidden = !(navigator.deviceMemory < 4);
modelOf('genai').then(({ files }) => {
  size = files.reduce((sum, part) => sum + part.size, 0);
  showOpen();
  open.disabled = false;
}).catch(fail);
