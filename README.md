<div align="center">
  <a href="https://jonasheinle.de">
    <img src="https://raw.githubusercontent.com/Kataglyphis/AccelerANTgine/develop/images/logo.svg" alt="Latte art in the shape of an ant" width="200" />
  </a>

  <h1>AccelerANTgine</h1>

  <h4>The Kataglyphis family's C++23 inference core: ONNX Runtime on GStreamer media.</h4>
</div>

<!-- readme-badges:start -->
<table align="center">
<tr><td align="right"><b>Build</b></td><td><a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/linux-x64.yml"><img alt="Build" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/linux-x64.yml?branch=develop&amp;event=push&amp;label=Build&amp;style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/nightly.yml"><img alt="Nightly" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/nightly.yml?branch=develop&amp;label=Nightly&amp;style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions"><img alt="All workflows" src="https://img.shields.io/badge/All%20workflows-lightgrey?style=flat-square"></a></td></tr>
<tr><td align="right"><b>Platforms</b></td><td><a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/linux-x64.yml"><img alt="Linux x64" src="https://img.shields.io/badge/Linux%20x64-blue?style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/linux-arm64.yml"><img alt="Linux arm64" src="https://img.shields.io/badge/Linux%20arm64-blue?style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/linux-riscv64.yml"><img alt="Linux riscv64" src="https://img.shields.io/badge/Linux%20riscv64-blue?style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/windows-x64.yml"><img alt="Windows x64" src="https://img.shields.io/badge/Windows%20x64-blue?style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/windows-arm64-cross.yml"><img alt="Windows arm64" src="https://img.shields.io/badge/Windows%20arm64-blue?style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/linux-gpu-candidate.yml"><img alt="Linux GPU" src="https://img.shields.io/badge/Linux%20GPU-blue?style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/windows-gpu-candidates.yml"><img alt="Windows GPU" src="https://img.shields.io/badge/Windows%20GPU-blue?style=flat-square"></a></td></tr>
<tr><td align="right"><b>Release</b></td><td><a href="https://github.com/Kataglyphis/AccelerANTgine/releases/latest"><img alt="Latest release" src="https://img.shields.io/github/v/release/Kataglyphis/AccelerANTgine?label=Latest%20release&amp;style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/release.yml"><img alt="Release" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/release.yml?branch=main&amp;event=push&amp;label=Release&amp;style=flat-square"></a></td></tr>
<tr><td align="right"><b>Quality</b></td><td><a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/lint-gates.yml"><img alt="Lint gates" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/lint-gates.yml?branch=develop&amp;event=push&amp;label=Lint%20gates&amp;style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/code-quality-report.yml"><img alt="Code quality" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/code-quality-report.yml?branch=develop&amp;event=push&amp;label=Code%20quality&amp;style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/python-static.yml"><img alt="Python static" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/python-static.yml?branch=develop&amp;event=push&amp;label=Python%20static&amp;style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/powershell-quality.yml"><img alt="PowerShell" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/powershell-quality.yml?branch=develop&amp;event=push&amp;label=PowerShell&amp;style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/submodule-pins.yml"><img alt="Submodule pins" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/submodule-pins.yml?branch=develop&amp;event=push&amp;label=Submodule%20pins&amp;style=flat-square"></a></td></tr>
<tr><td align="right"><b>Security</b></td><td><a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/security-audit.yml"><img alt="Security audit" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/security-audit.yml?branch=develop&amp;event=push&amp;label=Security%20audit&amp;style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/codeql.yml"><img alt="CodeQL" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/codeql.yml?branch=develop&amp;label=CodeQL&amp;style=flat-square"></a> <a href="https://github.com/Kataglyphis/AccelerANTgine/actions/workflows/renovate-entrypoint.yml"><img alt="Renovate" src="https://img.shields.io/github/actions/workflow/status/Kataglyphis/AccelerANTgine/renovate-entrypoint.yml?branch=develop&amp;event=push&amp;label=Renovate&amp;style=flat-square"></a></td></tr>
<tr><td align="right"><b>Community</b></td><td><a href="https://github.com/Kataglyphis/AccelerANTgine"><img alt="Top language" src="https://img.shields.io/github/languages/top/Kataglyphis/AccelerANTgine?style=flat-square"></a> <a href="https://www.youtube.com/channel/UC3LZiH4sZzzaVBCUV8knYeg"><img alt="YouTube" src="https://img.shields.io/badge/YouTube-Kataglyphis-FF0000?logo=youtube&amp;logoColor=white&amp;style=flat-square"></a> <a href="https://twitter.com/Cataglyphis_"><img alt="X" src="https://img.shields.io/badge/X-@Cataglyphis__-000000?logo=x&amp;logoColor=white&amp;style=flat-square"></a> <a href="https://www.paypal.com/donate/?hosted_button_id=BX9AVVES2P9LN"><img alt="Donate" src="https://img.shields.io/badge/Donate-PayPal-00457C?logo=paypal&amp;logoColor=white&amp;style=flat-square"></a></td></tr>
</table>
<!-- readme-badges:end -->

[**Docs site**](https://hardwareacceleratedai.jonasheinle.de/) ·
[Browser demo](https://hardwareacceleratedai.jonasheinle.de/stable/app/) ·
[Browser demo of develop](https://hardwareacceleratedai.jonasheinle.de/develop/app/)

AccelerANTgine is a C++23 library running ONNX Runtime models on GStreamer media and streaming over WebRTC. It exposes a C API, Python bindings and a CLI.
CI builds and tests five lanes in the family's container images.

## Highlights

| Hardware | Systems | Inference on | Status |
| --- | --- | --- | --- |
| PC, x64 | Linux, Windows | CPU | ✅ Released |
| PC and board, arm64 | Linux, Windows | CPU | ✅ Released |
| NVIDIA GPU, x64 | Linux, Windows | CUDA | ✅ Released, run on an RTX 2080 |
| AMD GPU, x64 | Linux | MIGraphX | ✅ Released, run on an RX 9070 XT |
| AMD GPU, x64 | Windows | DirectML | ✅ Released, run on an RX 9070 XT |
| riscv64 | Linux | CPU | 🟡 Tested under QEMU, no package |

What each package needs: [execution providers](https://hardwareacceleratedai.jonasheinle.de/execution_providers.html).

- **One library, three surfaces:** a C API for native embedders, Python bindings and a CLI.
- **ONNX Runtime on GStreamer media:** YOLO detection on pipeline frames, WebRTC out through `webrtcsink`.
- **C++23 named modules**, with Rust called from C++ through corrosion and cxx.
- **Five CI lanes:** Linux x64, arm64 and riscv64, Windows x64 and arm64.
- **Five C++ suites and the Python tests,** Debug under ASan, UBSan and TSan. The golden suite runs the released model.
- **Releases that start outside the image:** `.deb`, tarball, AppImage, setup `.exe`, MSI, MSIX, zip and Python wheels.

## Quick start

```bash
git clone --recurse-submodules --branch develop https://github.com/Kataglyphis/AccelerANTgine.git
cd AccelerANTgine
cmake --preset linux-debug-clang && cmake --build --preset linux-debug-clang
```

Run it in the family's Linux image (`ghcr.io/kataglyphis/kataglyphis_beschleuniger:latest`):
configure needs its chain-built ONNX Runtime. On Windows,
`pwsh -NoProfile -File .\scripts\windows\Invoke-ContainerBuild.ps1` builds in the Windows image.
A release needs no build:
[Install From A Release](https://hardwareacceleratedai.jonasheinle.de/getting_started.html#install-from-a-release).

## Documentation

| Topic | Read |
| --- | --- |
| Prerequisites, a release install, presets, the Rust crate, Python | [Getting Started](https://hardwareacceleratedai.jonasheinle.de/getting_started.html) |
| Key features, project layout, dependencies, what CI builds with | [Overview](https://hardwareacceleratedai.jonasheinle.de/overview.html) |
| Native CPU-lane contracts and the test behind each cell | [Support Matrix](https://hardwareacceleratedai.jonasheinle.de/support-matrix.html) |
| Frame formats, model contracts, inference errors | [Inference](https://hardwareacceleratedai.jonasheinle.de/inference_preprocessing.html) |
| Language models on ONNX Runtime GenAI: C++, C, Python and the CLI | [Text generation](https://hardwareacceleratedai.jonasheinle.de/text_generation.html) |
| The detector and a chat in the browser, and C++ and Rust as WebAssembly | [WebAssembly](https://hardwareacceleratedai.jonasheinle.de/webassembly.html) |
| Tests, CI argument checks, profiling, static analysis | [Development Workflow](https://hardwareacceleratedai.jonasheinle.de/development_workflow.html) |
| Windows container builds, shared runtime staging and host runs | [Windows Workflow](https://hardwareacceleratedai.jonasheinle.de/windows_workflow.html) |
| Which provider runs where, and its package | [Execution providers](https://hardwareacceleratedai.jonasheinle.de/execution_providers.html) |
| Log levels (`--log_level`, `ACCELERANTGINE_LOG_LEVEL`) | [Logging](https://hardwareacceleratedai.jonasheinle.de/getting_started.html#logging) |
| Third-party licences in every package and wheel | [Licenses](https://hardwareacceleratedai.jonasheinle.de/third_party_licenses.html) |
| The C++ and C API | [API Reference](https://hardwareacceleratedai.jonasheinle.de/api_reference.html) |
| Include graphs | [Include graphs](https://hardwareacceleratedai.jonasheinle.de/graphviz_files.html) |
| What CI runs: the chain, the lanes, the release | [Continuous integration](https://hardwareacceleratedai.jonasheinle.de/ci.html) |
| Detection, MIGraphX, ONNX Runtime, LLVM: the traps | [Engineering notes](https://hardwareacceleratedai.jonasheinle.de/engineering_notes.html) |
| CI test results and coverage | [Test Results](https://hardwareacceleratedai.jonasheinle.de/test-results/index.html) |
| Quality reports, Ruff, ty, PowerShell checks | [quality tooling](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/code-quality-tooling.md) |
| The demo's model, fetched by checksum | [models/README.md](https://github.com/Kataglyphis/AccelerANTgine/blob/develop/models/README.md) |
| Rules and commands for agents and contributors | [AGENTS.md](https://github.com/Kataglyphis/AccelerANTgine/blob/develop/AGENTS.md) |
| Known work | [BACKLOG.md](https://github.com/Kataglyphis/AccelerANTgine/blob/develop/BACKLOG.md) |
| Changes | [CHANGELOG.md](https://github.com/Kataglyphis/AccelerANTgine/blob/develop/CHANGELOG.md) |

## Contributing and contact

AccelerANTgine is one of the [Kataglyphis repositories](https://github.com/Kataglyphis/ANTfrastructure/blob/develop/docs/repository-family.md),
which share one way to contribute and one contact. Licence: MIT, see [LICENSE](https://github.com/Kataglyphis/AccelerANTgine/blob/develop/LICENSE).
