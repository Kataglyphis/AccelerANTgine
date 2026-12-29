// The demo's texts without a browser: every key a page or the script uses has its words in every language.
import assert from 'node:assert/strict';
import { readFileSync } from 'node:fs';
import path from 'node:path';
import { test } from 'node:test';
import { pathToFileURL } from 'node:url';
import { MESSAGES, REASONS, TEXTS, spoken } from '../../Web/texts.mjs';

const hub = path.resolve(process.env.ANTFRASTRUCTURE_DIR ?? 'third_party/ANTfrastructure');
const PAGES = ['Web/index.html', 'Web/site-index.html', 'scripts/linux/web_demo_data.py'];
const keys = (table) => Object.keys(table).sort();

test('the pages use exactly the keys that German and French have', () => {
  const used = PAGES.flatMap((page) => [...readFileSync(page, 'utf8').matchAll(/ data-(?:text|label)="([^"]+)"/g)].map((match) => match[1]));
  assert.ok(used.length > 30, `only ${used.length} keys found`);
  for (const language of ['de', 'fr']) assert.deepEqual(keys(TEXTS[language]), [...new Set(used)].sort(), language);
});

test('the script has the same messages in every language', () => {
  for (const language of ['de', 'fr']) assert.deepEqual(keys(MESSAGES[language]), keys(MESSAGES.en), language);
});

test('every reason of the loader has its German and French', async () => {
  const loader = await import(pathToFileURL(path.join(hub, 'shared/web/javascript/ort-web-loader.mjs')));
  for (const language of ['de', 'fr']) assert.deepEqual(keys(REASONS[language]), keys(loader.REASONS), language);
});

test('the first language the demo speaks wins, whatever its region, else English', () => {
  assert.equal(spoken([null, 'de-AT', 'en']), 'de');
  assert.equal(spoken(['fr', 'de']), 'fr');
  assert.equal(spoken(['it', 'FR-ca']), 'fr');
  assert.equal(spoken(['frr', 'constructor']), 'en');
  assert.equal(spoken([]), 'en');
});
