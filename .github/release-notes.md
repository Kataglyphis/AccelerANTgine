## Which file do I need?

**AccelerANTgine**, the library with its command line:

| System | Download |
| --- | --- |
| Windows, most computers | [Installer (MSI)](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Windows-x86_64.msi) |
| Windows on ARM | [Installer (MSI)](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Windows-aarch64.msi) |
| Debian, Ubuntu | [x64](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Linux-x86_64.deb), [ARM](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Linux-aarch64.deb) (`.deb`) |
| Any other Linux | [x64](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Linux-x86_64.AppImage), [ARM](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Linux-aarch64.AppImage) (AppImage) |

**With a graphics card**, on x64:

| Card | Windows | Debian, Ubuntu | Any other Linux |
| --- | --- | --- | --- |
| NVIDIA | [Installer (MSI)](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Windows-x86_64-gpu-nvidia.msi) | [`.deb`](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Linux-x86_64-gpu-nvidia.deb) | [AppImage](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Linux-x86_64-gpu-nvidia.AppImage) |
| AMD | [Installer (MSI)](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Windows-x86_64-gpu-amd.msi) | [`.deb`](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Linux-x86_64-gpu-amd.deb) | [AppImage](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/AccelerANTgine-{version}-Linux-x86_64-gpu-amd.AppImage) |

- **What a graphics card package needs:** CUDA and cuDNN for NVIDIA, ROCm with MIGraphX for AMD on Linux, only the
  driver for AMD on Windows. See
  [execution providers](https://github.com/Kataglyphis/AccelerANTgine/blob/v{version}/docs/source/execution_providers.rst).
- **Python?** The `.whl` files are for CPython 3.15 on Linux. Those with `cp315t` are for the build without the GIL.
- **Windows warns about an unknown publisher?** Windows does not know the project's signature. Choose *More info*, then
  *Run anyway*.
- **Every other format, and how to install each:**
  [install from a release](https://github.com/Kataglyphis/AccelerANTgine/blob/v{version}/docs/source/getting_started.rst#install-from-a-release).
- **The FFmpeg, x264, x265 and dav1d files** are the sources of the libraries in the Windows packages. You need them only
  to rebuild those.
- [`SHA256SUMS`](https://github.com/Kataglyphis/AccelerANTgine/releases/download/v{version}/SHA256SUMS) lists the checksum
  of every file.

