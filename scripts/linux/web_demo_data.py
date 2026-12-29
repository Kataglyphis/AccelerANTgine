#!/usr/bin/env python3
"""Writes the browser demo's about.json, from the CLI's inference config, and its page of license texts."""

from __future__ import annotations

import argparse
import html
import json
import tomllib
from pathlib import Path

# What the page needs of the config's [model] table; a missing key must stop the build, not the visitor.
SETTINGS = ("input_width", "input_height", "confidence_threshold", "iou_threshold", "output_layout")
LICENSE_WORDS = ("license", "licence", "notice", "copying", "copyright", "ofl")
PAGE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title data-text="licenses-title">Licenses of the browser demo</title>
<link rel="icon" type="image/svg+xml" href="../logo.svg">
<link rel="stylesheet" href="../css/fonts.css">
<link rel="stylesheet" href="../css/brand.css">
<link rel="stylesheet" href="../css/app.css">
</head>
<body>
<header>
  <h1 data-text="licenses-title">Licenses of the browser demo</h1>
  <select id="language" class="kg-button" aria-label="Language" data-label="language">
    <option value="de" lang="de">Deutsch</option>
    <option value="en" lang="en">English</option>
    <option value="fr" lang="fr">Français</option>
  </select>
</header>
<p data-text="licenses-lead">This demo ships AccelerANTgine, OxidANT and its crates, ONNX Runtime Web, the two models, the Roboto font and the sample picture.</p>
<ul>
{rows}
</ul>
<p><a href="../index.html" data-page data-text="licenses-back">Back to the demo</a></p>
<script type="module" src="../language.mjs"></script>
</body>
</html>
"""


def detector_settings(config: Path) -> dict[str, object]:
    """The [model] values the native CLI runs the same model with."""
    model = tomllib.loads(config.read_text(encoding="utf-8"))["model"]
    return {key: model[key] for key in SETTINGS}


def license_files(app: Path) -> list[str]:
    """Every license or notice text the site ships, by its path below the app."""
    return sorted(
        path.relative_to(app).as_posix()
        for path in app.rglob("*")
        if path.is_file() and path.suffix != ".html" and any(word in path.name.lower() for word in LICENSE_WORDS)
    )


def license_page(files: list[str]) -> str:
    """A plain page that links each text."""
    names = [html.escape(name) for name in files]
    return PAGE.format(rows="\n".join(f'  <li><a href="../{name}">{name}</a></li>' for name in names))


def main() -> None:
    """Both files, into the app's directory."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--app", type=Path, required=True)
    parser.add_argument("--config", type=Path, required=True)
    for name in ("--channel", "--version", "--commit"):
        parser.add_argument(name, required=True)
    args = parser.parse_args()
    about = {
        "channel": args.channel,
        "version": args.version,
        "commit": args.commit,
        "detector": detector_settings(args.config),
    }
    (args.app / "about.json").write_text(json.dumps(about, indent=2) + "\n", encoding="utf-8")
    (args.app / "licenses" / "index.html").write_text(license_page(license_files(args.app)), encoding="utf-8")


if __name__ == "__main__":
    main()
