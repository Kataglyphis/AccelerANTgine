// A demo page's language: ?lang= in the address, else the browser's. The menu changes the address, so a link keeps the language.
import { MESSAGES, TEXTS, spoken } from './texts.mjs';

const menu = document.getElementById('language');
const marked = [...document.querySelectorAll('[data-text]')].map((node) => [node, node.dataset.text, node.textContent]);
const labelled = [...document.querySelectorAll('[data-label]')].map((node) => [node, node.dataset.label, node.ariaLabel]);

export let language = spoken([new URL(location).searchParams.get('lang'), ...navigator.languages]);

/** One of the script's messages in the page's language. */
export const say = (key, ...values) => MESSAGES[language][key](...values);

function withLanguage(address) {
  const url = new URL(address);
  url.searchParams.set('lang', language);
  return url;
}

function translate() {
  const texts = TEXTS[language];
  document.documentElement.lang = language;
  menu.value = language;
  for (const [node, key, english] of marked) node.textContent = texts?.[key] ?? english;
  for (const [node, key, english] of labelled) node.ariaLabel = texts?.[key] ?? english;
  for (const link of document.querySelectorAll('a[data-page]')) link.href = withLanguage(link.href);
}

menu.addEventListener('change', () => {
  language = menu.value;
  history.replaceState(null, '', withLanguage(location));
  translate();
  document.dispatchEvent(new Event('languagechange'));
});
translate();
