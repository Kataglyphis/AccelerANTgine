#!/usr/bin/env python3
"""Pass one matrix row's immutable artifact identity, and its producer proof, between trusted CI jobs."""

import importlib
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "third_party/ANTfrastructure/shared/python"))
metadata = importlib.import_module("gpu_artifact_metadata")

PROMOTION = metadata.Contract(
    values={"producer_proof_sha256": "GPU_PRODUCER_PROOF_SHA256"}
)

if __name__ == "__main__":
    sys.exit(metadata.main(PROMOTION))
