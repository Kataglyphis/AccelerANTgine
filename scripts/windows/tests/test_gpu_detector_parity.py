#!/usr/bin/env python3
"""The demo's part of the hub's Windows parity check, and the GPU lane that runs it.

A stand-in writes the demo's files; the hub's own verifiers read them. No GPU, ONNX Runtime or real inference runs.
"""

import contextlib
import hashlib
import importlib
import importlib.util
import io
import json
import os
import subprocess
import tempfile
import unittest
from pathlib import Path
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[3]
spec = importlib.util.spec_from_file_location("parity", ROOT / "scripts/windows/check_gpu_detector_parity.py")
if spec is None or spec.loader is None:
    raise ImportError("cannot load check_gpu_detector_parity.py")
parity = importlib.util.module_from_spec(spec)
spec.loader.exec_module(parity)
PROVIDERS = importlib.import_module("verify_ort_profile").PROVIDERS


def stand_in_demo(command: list[str], fault: str) -> None:
    """What AccelerANTgine_demo.exe leaves behind; the fault hits the last GPU process alone."""
    options = dict(zip(command[1::2], command[2::2], strict=True))
    output, repeat, folder = (Path(options[f"--{name}"]) for name in ("detector-output", "detector-repeat-output", "profile"))
    fault = fault if output.stem == "gpu2" else ""
    cats = [
        {"class": 15, "score": 0.9, "box": [10, 60, 30, 95]},
        {"class": 15, "score": 0.4 if fault == "other score" else 0.7, "box": [50, 20, 80, 60]},
    ]
    for result in (output, repeat):
        result.write_text(json.dumps({"schema_version": 1, "width": 100, "height": 100, "detections": cats}))
    provider = PROVIDERS["cpu" if fault == "ran on the CPU" else options["--device"]]
    events: list[dict[str, object]] = []
    for start in (0, 100):
        events.append({"cat": "Session", "name": "model_run", "ph": "X", "pid": 1, "ts": start, "dur": 90})
        events.append({"cat": "Node", "ph": "X", "pid": 1, "ts": start + 10, "dur": 20,
                       "args": {"provider": provider, "op_name": "Conv"}})
    folder.mkdir()
    for number in range(2 if fault == "two profiles" else 1):
        (folder / f"ort_{number}.json").write_text(json.dumps(events))


class ParityTest(unittest.TestCase):
    def setUp(self) -> None:
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        # The check resolves the stage, which expands an 8.3 TEMP such as RUNNER~1.
        self.base = Path(temp.name).resolve()
        self.stage = self.base / "bin"
        (self.stage / "models").mkdir(parents=True)
        for name in ("AccelerANTgine_demo.exe", "onnxruntime.dll"):
            (self.stage / name).touch()
        rows = []
        for name in ("model.onnx", "model.LICENSE", "model.NOTICE"):
            (self.stage / "models" / name).write_text(name)
            rows.append(f"{hashlib.sha256(name.encode()).hexdigest()} {name} https://example.invalid/{name}\n")
        lock = self.base / "models.lock"
        lock.write_text("".join(rows))
        self.assertTrue(parity.LOCK.is_file(), "the check reads the repository's own lock")
        locked = patch.object(parity, "LOCK", lock)
        locked.start()
        self.addCleanup(locked.stop)
        self.launched: list[dict[str, str]] = []
        self.adapters: list[list[str]] = []

    def check(self, device: str = "directml", index: str = "1", fault: str = "") -> Path:
        def run(command: list[str], *, cwd: Path | None = None, env: dict[str, str] | None = None) -> None:
            if command[0] == str(self.stage / "AccelerANTgine_demo.exe"):
                self.launched.append(dict(zip(command[1::2], command[2::2], strict=True)))
                stand_in_demo(command, fault)
            elif command[2].endswith("verify-dxgi-adapter.py"):
                self.adapters.append(command[3:])
            else:
                subprocess.run(command, check=True, capture_output=True, cwd=cwd, env=env)

        return parity.check_package(self.stage, device, index, self.base, run)

    def test_the_packaged_demo_runs_on_the_photo_once_on_the_cpu_and_twice_on_the_gpu(self) -> None:
        for device, index, adapters in (("cuda", "0", 0), ("directml", "1", 1)):
            with self.subTest(device=device):
                self.launched.clear()
                self.adapters.clear()
                work = self.check(device, index)
                self.assertEqual(work.parent, self.base)
                self.assertEqual([run["--device"] for run in self.launched], ["cpu", device, device])
                self.assertEqual({run["--device-id"] for run in self.launched}, {index})
                photo = str(ROOT / "third_party/ModelANT/contracts/fixtures/two_cats.jpg")
                self.assertEqual({run["--detector-image"] for run in self.launched}, {photo})
                self.assertEqual(len(self.adapters), adapters)

    def test_a_wrong_gpu_run_fails_in_the_hubs_verifier(self) -> None:
        for fault, verifier in (("other score", "compare_detector_parity.py"), ("ran on the CPU", "verify_ort_profile.py")):
            with self.subTest(fault=fault), self.assertRaises(subprocess.CalledProcessError) as refused:
                self.check(fault=fault)
            self.assertEqual(Path(refused.exception.cmd[2]).name, verifier)
        with self.assertRaisesRegex(ValueError, "expected one gpu2 .*profile"):
            self.check(fault="two profiles")

    def test_a_package_with_another_model_or_no_runtime_starts_no_demo(self) -> None:
        (self.stage / "models/model.onnx").write_text("another model")
        with self.assertRaises(subprocess.CalledProcessError):
            self.check()
        (self.stage / "onnxruntime.dll").unlink()
        with self.assertRaisesRegex(ValueError, "onnxruntime.dll"):
            self.check()
        self.assertEqual(self.launched, [])

    def test_another_photo_or_a_negative_index_starts_no_demo(self) -> None:
        with self.assertRaises(ValueError):
            self.check(index="-1")
        other = self.base / "other.jpg"
        other.write_bytes(b"another photo")
        with patch.object(parity, "PHOTO", other), self.assertRaises(ValueError):
            self.check()
        self.assertEqual(self.launched, [])

    def test_the_command_hands_its_arguments_on(self) -> None:
        with (
            patch.object(parity, "check_package", return_value=self.base) as check,
            patch.dict(os.environ, {"RUNNER_TEMP": str(self.base)}),
            contextlib.redirect_stdout(io.StringIO()),
        ):
            self.assertEqual(parity.main([str(self.stage), "--device", "directml", "--directml-index", "2"]), 0)
        check.assert_called_once_with(self.stage, "directml", "2", self.base)

    def test_a_refusal_ends_the_command_with_an_error(self) -> None:
        with contextlib.redirect_stderr(io.StringIO()) as told, self.assertRaises(SystemExit) as ended:
            parity.main([str(self.base / "missing"), "--device", "cuda"])
        self.assertEqual(ended.exception.code, 1)
        self.assertIn("Windows detector parity failed", told.getvalue())


def lane_compares_detections(workflow: str) -> bool:
    """The GPU job runs the check on the unpacked ZIP and stops when it fails."""
    job = workflow.split("\n  gpu-profile:\n", 1)[-1]
    command = "python -I scripts/windows/check_gpu_detector_parity.py $demos[0].DirectoryName --device $env:DEVICE --directml-index $index"
    guard = "if ($LASTEXITCODE -ne 0) { throw 'The packaged demo does not detect the same on the GPU as on the CPU.' }"
    return f"\n          {command}\n          {guard}\n" in job


class LaneTest(unittest.TestCase):
    def test_the_gpu_job_fails_with_the_comparison(self) -> None:
        workflow = (ROOT / ".github/workflows/windows-gpu-candidates.yml").read_text(encoding="utf-8")
        self.assertTrue(lane_compares_detections(workflow))
        for before, after in (
            ("python -I scripts/windows/check_gpu_detector_parity.py", "echo scripts/windows/check_gpu_detector_parity.py"),
            ("if ($LASTEXITCODE -ne 0) { throw 'The packaged demo", "if ($false) { throw 'The packaged demo"),
        ):
            with self.subTest(before=before):
                self.assertIn(before, workflow)
                self.assertFalse(lane_compares_detections(workflow.replace(before, after)))


if __name__ == "__main__":
    unittest.main()
