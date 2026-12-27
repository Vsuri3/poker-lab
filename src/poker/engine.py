"""Runs the C++ engine and reads the JSON it prints."""

from __future__ import annotations

import json
import subprocess
from pathlib import Path

BINARY = Path(__file__).resolve().parents[2] / "build" / "poker"


def run(*words: object, stdin: str = "") -> dict:
    if not BINARY.exists():
        raise ValueError("the C++ engine is not built yet, run `make` first")
    done = subprocess.run([str(BINARY), *map(str, words)], input=stdin, stdout=subprocess.PIPE,
                          stderr=subprocess.PIPE, text=True)
    if done.returncode:
        raise ValueError(done.stderr.strip().replace("poker: ", "", 1) or "the engine crashed")
    return json.loads(done.stdout)
