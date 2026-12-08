#!/usr/bin/env python3
"""Count where ONNX Runtime places a model's nodes: on MIGraphX (AMD's plugin) or on the CPU."""

import sys
from pathlib import Path

import onnxruntime as ort

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "third_party/ANTfrastructure/shared/python"))
from ort_plugin_eps import MIGRAPHX, select_plugin_device  # noqa: E402


def main() -> int:
    """Build one session; ORT's placement lines go to stderr for the caller to count."""
    if len(sys.argv) != 3 or sys.argv[2] not in ("migraphx", "cpu"):
        print("usage: migraphx_placement.py MODEL migraphx|cpu", file=sys.stderr)
        return 2
    model, which = sys.argv[1], sys.argv[2]
    options = ort.SessionOptions()
    options.log_severity_level = 0  # VERBOSE: the placement lines
    if which == "migraphx":
        device = select_plugin_device(ort, 0, MIGRAPHX)
        if device is None:
            print("MIGraphX plugin not selected", file=sys.stderr)
            return 3
        options.add_provider_for_devices([device], {"device_id": "0"})
        session = ort.InferenceSession(model, sess_options=options)
    else:
        session = ort.InferenceSession(model, sess_options=options, providers=["CPUExecutionProvider"])
    print(f"session providers: {session.get_providers()}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
