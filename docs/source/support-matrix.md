# Support Matrix

This page records the native CPU-lane contracts exercised by the five CI lanes. It does not generalize package or hand-run claims to every API. The table is rendered from [`docs/parity.toml`](../parity.toml); edit that file, not the block. The manifest names the test behind every `yes` and `part`. The lane and suite mapping is in [development workflow](development_workflow.rst#the-suites).

```bash
python3 third_party/ANTfrastructure/linux/scripts/parity_manifest.py --root . --write
```

A `yes` is limited to the feature title and its named test. It does not prove a live camera, a WebRTC stream, or a GPU run.

<!-- parity-matrix:begin -->
<!-- Rendered from docs/parity.toml by the hub's parity_manifest.py --write; edit the manifest. -->

| Feature | Linux x64 (CPU) | Linux arm64 (CPU) | Linux riscv64 (CPU) | Windows x64 (CPU) | Windows arm64 (CPU) |
| --- | :---: | :---: | :---: | :---: | :---: |
| C1 C ABI and C++ module contract | yes | yes | yes | yes | yes |
| C2 ONNX inference and detector contract | yes | yes | yes | yes | yes |
| M1 GStreamer API and frame-error contract | yes | yes | yes | yes | yes |
| W1 WebRTC configuration and unconfigured-error contract | yes | yes | yes | yes | yes |
| T1 Text generation C++ and CLI contract | yes | yes | yes | yes | yes |
| T2 C ABI sized options, schema, stop and cancel | yes | yes | yes | yes | yes |
| P1 CPU/XNNPACK choice and explicit provider refusal | yes | yes | yes | yes | yes |
| R1 Rust bridge to OxidANT's text engine and detector maths | yes | yes | yes | yes | yes |
| G1 nnstreamer tensor pipeline builders | part | part | part | part | part |
| S1 GStreamer audio appsink and Whisper captions | no | no | no | no | no |

`yes` a test proves it, `part` a test proves part and a row closes the rest, `no` a row closes it, `n/a` approved as not applicable.

The rows that close the `part` and `no` cells:

- **CON185**: G1 on every target
- **CON198**: G1 on every target
- **LAI-A4**: S1 on every target

<!-- parity-matrix:end -->

## Evidence boundaries

- GPU package evidence belongs to [execution providers](execution_providers.rst) and the [GPU receipt manifest](https://github.com/Kataglyphis/AccelerANTgine/blob/develop/.github/gpu-packages.json).
- Python's lane limits and live-WebRTC work remain in [BACKLOG.md](../../BACKLOG.md); they are not promoted to supported cells here.
- The open tensor and speech rows are intentional gaps. The manifest names their existing backlog rows.
- `G1` proves only the missing-element/error path, not tensor inference. `P1` proves selection or explicit refusal, not every provider's availability.
