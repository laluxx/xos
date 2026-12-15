#!/usr/bin/env python3
"""Align constructor separators in Monad GADTs (Cycle 41).

Usage (from any working directory):

    python core/tools/align_gadt_constructors.py --check
    python core/tools/align_gadt_constructors.py --write

The pass is deliberately lexically conservative: it only changes the whitespace
around the type separators of two-space-indented constructor *declarations*
immediately belonging to a `data` block. It does not rewrite data headers,
ordinary signatures, equations, comments, class declarations or older ADTs.
"""
from __future__ import annotations

import argparse
from pathlib import Path
import re
import sys

CORE = Path(__file__).resolve().parents[1]
DATA = re.compile(r"^data(?:\s|$)")
# Constructor identifiers can be ordinary or symbolic ([], ., _↝_, ...).
# A typed parameter `(x : A)` is NOT a constructor declaration.
CTOR = re.compile(r"^  (?P<name>(?!\()[^\s:][^:]*?)(?P<padding> +):(?P<space> *)(?P<body>.*)$")


def constructor_blocks(lines: list[str]) -> list[list[int]]:
    """Return type-constructor line indices, grouped by declaration."""
    blocks: list[list[int]] = []
    i = 0
    while i < len(lines):
        if not DATA.match(lines[i]):
            i += 1
            continue
        # Header may span lines; ignore traditional `data X = ...`.
        start = i
        j = i + 1
        while j < len(lines) and j - start <= 20 and lines[j].strip():
            if CTOR.match(lines[j]):
                break
            if lines[j].startswith(("data ", "class ", ";;;", "|", "module ")):
                break
            j += 1
        if j >= len(lines) or not CTOR.match(lines[j]):
            i += 1
            continue
        constructors: list[int] = []
        while j < len(lines) and lines[j].strip():
            line = lines[j]
            if line.startswith(("data ", "class ", ";;;", "|", "module ")):
                break
            if CTOR.match(line):
                constructors.append(j)
            j += 1
        if constructors:
            blocks.append(constructors)
        i = j
    return blocks


def align_text(source: str) -> str:
    lines = source.splitlines(keepends=True)
    contents = [line.rstrip("\r\n") for line in lines]
    endings = [line[len(contents[i]):] for i, line in enumerate(lines)]
    output = contents.copy()
    for block in constructor_blocks(contents):
        matches = [CTOR.match(contents[i]) for i in block]
        assert all(matches)
        width = max(len(m.group("name").rstrip()) for m in matches)
        target_type_column = 2 + width + 3
        for pos, index in enumerate(block):
            match = CTOR.match(contents[index])
            assert match
            name = match.group("name").rstrip()
            original_type_column = (match.start("body") if match.group("body")
                                    else match.start("body") + (0 if match.group("space") else 1))
            output[index] = ("  " + name + " " * (width - len(name) + 1) + ":"
                             + (" " + match.group("body") if match.group("body") else ""))
            # A multiline constructor ends at the next constructor or blank
            # separator, whichever comes first. Its indentation is preserved
            # relative to the earliest continuation indentation where needed.
            boundary = block[pos + 1] if pos + 1 < len(block) else len(contents)
            candidates: list[int] = []
            for j in range(index + 1, boundary):
                if not contents[j].strip() or contents[j].startswith((";;;", "|", "data ")):
                    break
                if contents[j][0].isspace() and not CTOR.match(contents[j]):
                    candidates.append(j)
                else:
                    break
            if not candidates:
                continue
            lengths = [len(contents[j]) - len(contents[j].lstrip(" ")) for j in candidates]
            minimal = min(lengths)
            for j, old_indent in zip(candidates, lengths):
                if minimal >= original_type_column - 2:
                    new_indent = old_indent + target_type_column - original_type_column
                else:
                    new_indent = target_type_column + old_indent - minimal
                output[j] = " " * max(new_indent, 0) + contents[j].lstrip(" ")
    return "".join(out + endings[i] for i, out in enumerate(output))


def scan(root: Path, write: bool) -> tuple[int, int, list[str]]:
    examined = 0
    modified: list[str] = []
    blocks = 0
    for path in sorted(root.rglob("*.mon")):
        source = path.read_text(encoding="utf-8")
        examined += 1
        blocks += len(constructor_blocks(source.splitlines()))
        target = align_text(source)
        if target != source:
            modified.append(str(path.relative_to(root)))
            if write:
                path.write_text(target, encoding="utf-8")
    return examined, blocks, modified


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    group = parser.add_mutually_exclusive_group(required=True)
    group.add_argument("--check", action="store_true", help="fail on misalignment")
    group.add_argument("--write", action="store_true", help="apply whitespace-only refactor")
    parser.add_argument("--root", type=Path, default=CORE)
    args = parser.parse_args()
    examined, blocks, modified = scan(args.root, args.write)
    print(f"Monad GADT alignment: {examined} source files, {blocks} typed data blocks, "
          f"{len(modified)} {'modified' if args.write else 'out of alignment'}")
    for path in modified:
        print("  " + path)
    return 1 if args.check and modified else 0


if __name__ == "__main__":
    sys.exit(main())
