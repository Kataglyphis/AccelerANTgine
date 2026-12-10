"""The docs conf connects Sphinx's GitHub anchor rewrite to the link checker."""

import ast
import pathlib

CONF = pathlib.Path(__file__).resolve().parents[2] / "docs" / "source" / "conf.py"


def _conf_tree() -> ast.Module:
    return ast.parse(CONF.read_text(encoding="utf-8"))


def test_conf_loads_the_github_anchor_rewrite_from_sphinx():
    loaded = [
        node.args[0].value
        for node in ast.walk(_conf_tree())
        if isinstance(node, ast.Call)
        and ast.unparse(node.func) == "importlib.import_module"
        and node.args
        and isinstance(node.args[0], ast.Constant)
    ]
    assert "sphinx.builders.linkcheck" in loaded, loaded


def test_conf_setup_connects_the_rewrite_to_linkcheck_uri_events():
    setup_fns = [
        node
        for node in _conf_tree().body
        if isinstance(node, ast.FunctionDef) and node.name == "setup"
    ]
    assert setup_fns, "docs/source/conf.py defines no setup(app)"
    calls = [ast.unparse(node) for node in ast.walk(setup_fns[0]) if isinstance(node, ast.Call)]
    assert any(
        "linkcheck-process-uri" in text and "rewrite_github_anchor" in text for text in calls
    ), calls
