#!/usr/bin/env python3
"""One --perf-host Python binding run: a warmed greedy reply's figures, or a replayed chat's; it says nothing about quality of the text."""

from __future__ import annotations

import argparse
import importlib
import json
import pathlib
import statistics
import sys

# The load every repository of the family times: third_party/ANTfrastructure/docs/fleet-health.md, "The shared load".
LOAD_FILE = pathlib.Path(__file__).resolve().parents[2] / "third_party/ANTfrastructure/shared/contracts/perf-host.json"
LOAD = json.loads(LOAD_FILE.read_text(encoding="utf-8"))["text"]
PROMPT = LOAD["prompt"]
TOKENS = LOAD["max_new_tokens"]
TIMED_REPLIES = LOAD["timed_replies"]
# Each turn sends every earlier message again, as TextGenerator.generate takes them.
CHAT_TURNS = (PROMPT, *LOAD["follow_ups"])
CHAT_REPEATS = LOAD["timed_chats"]


def run(model: str) -> dict[str, float]:
    """Median time to first token and decode rate of greedy replies, after one warming reply."""
    ki = importlib.import_module("kataglyphis_inference")
    generator = ki.TextGenerator()
    generator.initialize(pathlib.Path(model))
    options = ki.GenerationOptions()
    options.max_new_tokens = TOKENS
    # Sampling from the top token is greedy, yet it takes a fresh generator: each first token is a whole prefill again.
    options.temperature = 1.0
    options.top_k = 1
    messages = [("user", PROMPT)]
    generator.generate(messages, options)
    results = [generator.generate(messages, options) for _ in range(TIMED_REPLIES)]
    return {
        "ttft_ms": statistics.median(r.time_to_first_token_ms for r in results),
        "decode_tok_s": statistics.median(r.decode_tokens_per_second for r in results),
    }


def chat(model: str) -> dict[str, float]:
    """Median time to first token of the first and the last turn of CHAT_TURNS, after one warming reply."""
    ki = importlib.import_module("kataglyphis_inference")
    generator = ki.TextGenerator()
    generator.initialize(pathlib.Path(model))
    options = ki.GenerationOptions()
    options.max_new_tokens = TOKENS
    options.temperature = 0.0
    generator.generate([("user", PROMPT)], options)
    first, last = [], []
    for _ in range(CHAT_REPEATS):
        messages: list[tuple[str, str]] = []
        ttfts = []
        for question in CHAT_TURNS:
            messages.append(("user", question))
            result = generator.generate(messages, options)
            ttfts.append(result.time_to_first_token_ms)
            messages.append(("assistant", result.text))
        first.append(ttfts[0])
        last.append(ttfts[-1])
    return {"turn1_ttft_ms": statistics.median(first), "turn5_ttft_ms": statistics.median(last)}


def main(argv: list[str] | None = None) -> int:
    """Print one run's figures as the last stdout line."""
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--model", required=True, help="a GenAI model directory")
    ap.add_argument("--chat", action="store_true", help="replay CHAT_TURNS and time the first and the last turn")
    args = ap.parse_args(argv)
    sys.stdout.write(json.dumps(chat(args.model) if args.chat else run(args.model)) + "\n")
    return 0


if __name__ == "__main__":
    sys.exit(main())
