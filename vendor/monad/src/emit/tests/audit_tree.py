#!/usr/bin/env python3
"""Fail-closed source-tree hygiene and architecture audit for Monad Emit."""
from pathlib import Path
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
SKIP_DIRS = {"build", ".git", "__pycache__"}
TEXT_SUFFIXES = {".c", ".h", ".org", ".py", ".md", ".def", ""}

# Construct retired spellings so the audit does not contain the spellings it bans.
FORBIDDEN = [
    "ny" + "trix",
    "ny" + "ir",
    "ny" + "_native",
    "__" + "ny",
    "ny" + "_fn_",
    "ny" + "lit",
    ".L" + "ny",
    "AST_" + "FALLBACK",
]
RETIRED_HEADING_WORDS = ("H" + "1", "H" + "2")
SOURCE_SUFFIXES = {".c", ".h", ".def"}

errors = []
source_count = 0
for path in sorted(ROOT.rglob("*")):
    if not path.is_file() or any(part in SKIP_DIRS for part in path.parts):
        continue
    if path.suffix not in TEXT_SUFFIXES and path.name != "Makefile":
        continue
    try:
        data = path.read_bytes()
        text = data.decode("utf-8")
    except (UnicodeDecodeError, OSError):
        continue
    rel = path.relative_to(ROOT)
    if data and not data.endswith(b"\n"):
        errors.append(f"{rel}: missing final newline")
    folded = text.casefold()
    for token in FORBIDDEN:
        if token.casefold() in folded:
            errors.append(f"{rel}: retired identity/capability token: {token}")
    for token in RETIRED_HEADING_WORDS:
        if re.search(rf"(?<![A-Za-z0-9_]){re.escape(token)}(?![A-Za-z0-9_])", text):
            errors.append(f"{rel}: retired literal heading word: {token}")

    if path.suffix in SOURCE_SUFFIXES:
        source_count += 1
        first = text.splitlines()[0] if text else ""
        if not first.startswith("/// "):
            errors.append(f"{rel}: source must start with semantic /// heading")
        if "//// " not in text:
            errors.append(f"{rel}: source lacks semantic //// section boundary")
        if path.suffix in {".c", ".h"} and path.name not in first:
            errors.append(f"{rel}: leading heading must name its file")

makefile = ROOT / "Makefile"
if makefile.exists():
    text = makefile.read_text(encoding="utf-8")
    if not text.startswith("# /// Makefile") or "# //// " not in text:
        errors.append("Makefile: semantic heading convention violated")

if errors:
    print("emit audit: FAILED", file=sys.stderr)
    for error in errors:
        print(f"  {error}", file=sys.stderr)
    raise SystemExit(1)

print(f"emit audit: clean identity/newlines/semantic headings across {source_count} source files")
