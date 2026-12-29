// Requests between the page and its workers: each gets a number, any news on the way, and one answer or error.

/** In a worker: runs `tasks[task](request, tell)` for each request and posts its `{ result, transfer }`. */
export function serve(tasks) {
  self.onmessage = async ({ data: { id, task, ...request } }) => {
    try {
      const { result, transfer = [] } = await tasks[task](request, (news) => self.postMessage({ id, news }));
      self.postMessage({ id, result }, transfer);
    } catch (error) {
      // ONNX Runtime's module throws bare numbers; without a text the page would take the failure for an answer.
      self.postMessage({ id, error: String(error?.message ?? error) });
    }
  };
}

/** On the page: starts the worker in `file`; `ask` resolves with a request's answer. */
export function startWorker(file) {
  const worker = new Worker(new URL(file, import.meta.url), { type: 'module' });
  const waiting = new Map();
  let asked = 0;
  function drop(message) {
    for (const { reject } of waiting.values()) reject(new Error(message));
    waiting.clear();
  }
  worker.onmessage = ({ data: { id, news, result, error } }) => {
    const { resolve, reject, onNews } = waiting.get(id);
    if (news !== undefined) {
      onNews(news);
      return;
    }
    waiting.delete(id);
    if (error === undefined) resolve(result); else reject(new Error(error));
  };
  // A module the worker cannot load answers no request; without this the page would wait for ever.
  worker.onerror = (event) => { event.preventDefault(); drop('a part of this page did not load; reload it'); };
  return {
    ask: (request, { transfer = [], onNews = () => {} } = {}) => new Promise((resolve, reject) => {
      waiting.set(++asked, { resolve, reject, onNews });
      worker.postMessage({ id: asked, ...request }, transfer);
    }),
    close(message) {
      worker.terminate();
      drop(message);
    },
  };
}
