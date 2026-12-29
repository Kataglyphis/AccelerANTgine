// The site's own files, for the page and its workers. A model file is checked against the manifest the build wrote.
export const base = new URL('./', import.meta.url).href;

export async function fetched(path, options) {
  const response = await fetch(new URL(path, base), options);
  if (!response.ok) throw new Error(`${path}: HTTP ${response.status}`);
  return response;
}

/** The site's model of this kind: `file` is the detector, `genai` the chat's directory. */
export async function modelOf(kind) {
  const { models } = await (await fetched('models/manifest.json', { cache: 'no-cache' })).json();
  return models.find((model) => model.kind === kind);
}

/** The file's bytes; `onBytes` hears the length of each part that arrives. */
export async function modelBytes({ file, path, sha256 }, onBytes = () => {}) {
  const count = new TransformStream({ transform(part, out) { onBytes(part.length); out.enqueue(part); } });
  const bytes = await new Response((await fetched(path)).body.pipeThrough(count)).arrayBuffer();
  const digest = new Uint8Array(await crypto.subtle.digest('SHA-256', bytes));
  // Checked first: a cut-off download would fail inside ONNX Runtime with a message nobody can read.
  if (Array.from(digest, (byte) => byte.toString(16).padStart(2, '0')).join('') !== sha256) throw new Error(`${file} arrived damaged; reload the page`);
  return new Uint8Array(bytes);
}
