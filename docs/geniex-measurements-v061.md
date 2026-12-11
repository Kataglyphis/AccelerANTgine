# GenieX v0.6.1 measurements

These measurements were taken on GenieX v0.6.1 (llama.cpp `0eadefe`) on 2026-09-05, on the
Snapdragon host. They moved here from the ANTfrastructure page
[GenieX on Snapdragon](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/geniex-local-ai-setup.md), by the owner's decision. The v0.5.0
measurements were removed from that page. Each row was re-measured on the host after the update, not read from a changelog.

<a id="cap-2048"></a>

## The 2048-token output ceiling is gone (v0.6.1)

**Gone.** A request with `max_tokens: 3000` returns 3000 completion tokens. The cap that remains is `--max-tokens`, a parameter of the experiment.

<a id="prefix-cache"></a>

## Prefix cache: incremental prefill (v0.6.1)

**Incremental prefill.** An identical request of about 4k tokens took 13.9 s cold and **0.1 s** warm. The same prefix with about 800 tokens appended took **0.9 s**.

<a id="qairt-context"></a>

## The QAIRT 4096-token context ceiling (v0.6.1)

**Unchanged, with a clean error.** Answers of about 2.3k tokens work. Requests of about 5.7k and 9.1k tokens return HTTP 400 `context_length_exceeded`. The ceiling is compiled into the bundle, not a server setting, so no release moves it; opencode's preamble still does not fit.

<a id="i-quants"></a>

## Sub-4-bit i-quants still produce garbage (v0.6.1)

**Unchanged.** Re-verified after updating to v0.6.1, which bumps the build from `873e5d8` to `0eadefe`: on three trivial questions `IQ3_XXS` answers 0/3 (`'一侧osesnce majority coli…'`), while `Q4_0`, `Q3_K_M` and `Q2_K` from the same repository answer 3/3. The tool `inspect_gguf.py` still refuses these files, and should.
