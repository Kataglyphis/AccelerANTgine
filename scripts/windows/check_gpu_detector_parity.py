#!/usr/bin/env python3
"""Compare the GPU and CPU detections of the packaged demo, from an extracted Windows ZIP; the comparison is the hub's."""

from __future__ import annotations

import argparse
import importlib
import os
import subprocess
import sys
import tempfile
from collections.abc import Callable
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HUB = ROOT / "third_party/ANTfrastructure"
PHOTO = ROOT / "third_party/ModelANT/contracts/fixtures/two_cats.jpg"
LOCK = ROOT / "models/models.lock"
sys.path.insert(0, str(HUB / "shared/python"))

# ty resolves no import through the path above, so a static import fails the strict Python lane.
shared = importlib.import_module("check_detector_parity")


def check_package(
    stage: Path, device: str, index: str, temp_root: Path, run: Callable[..., object] = shared.run_child
) -> Path:
    """The packaged runtime, the photo, the locked model and the adapter first, then the hub's three detector processes."""
    shared.validate_device(device, index)
    stage = stage.resolve(strict=True)
    shared.verify_runtime(stage)
    shared.verify_fixture(PHOTO)
    models = ["--root", str(stage), "--directory", str(stage / "models"), "--lock", str(LOCK)]
    run([sys.executable, "-I", str(HUB / shared.MODEL_CHECK), *models])
    shared.verify_adapter(HUB, device, index, run)
    work = shared.new_work("accelerantgine-windows-parity-", temp_root)

    def launch(label: str, output: Path, repeat: Path, profile: Path) -> list[str]:
        options = {
            "--device": "cpu" if label == "cpu" else device,
            "--device-id": index,
            "--detector-image": PHOTO,
            "--detector-output": output,
            "--detector-repeat-output": repeat,
            "--profile": profile,
        }
        return [str(stage / "AccelerANTgine_demo.exe"), *(str(word) for pair in options.items() for word in pair)]

    def run_and_collect(command: list[str], *, cwd: Path | None = None, env: dict[str, str] | None = None) -> None:
        run(command, cwd=cwd, env=env)
        # The demo writes its profile into a folder of its own, and the hub looks beside the outputs.
        for profile in list(work.glob("*-profile/*.json")):
            profile.rename(work / f"{profile.parent.name}-{profile.name}")

    return shared.check_parity(HUB, stage, device, index, work, launch, run_and_collect)


def main(argv: list[str] | None = None) -> int:
    """The command line of the neighbours' checks: STAGE --device cuda|directml [--directml-index N]."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("stage", type=Path, help="the folder of AccelerANTgine_demo.exe")
    parser.add_argument("--device", choices=("cuda", "directml"), required=True)
    parser.add_argument("--directml-index", default="0", help="the AMD card's DXGI adapter index")
    args = parser.parse_args(argv)
    temp_root = Path(os.environ.get("RUNNER_TEMP") or tempfile.gettempdir())
    try:
        work = check_package(args.stage, args.device, args.directml_index, temp_root)
    except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Windows detector parity failed: {error}\n")
    print(f"Windows detector parity of the extracted package passed; results and profiles: {work}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
