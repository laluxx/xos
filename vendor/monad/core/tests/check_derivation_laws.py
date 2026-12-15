#!/usr/bin/env python3
"""Cycle 17: check nullary executable-law syntax across Derivation sources.

This is a *source-format* preflight, not a Monad parser, type checker, or
proof checker. It only detects the legacy ``law name :: Bool`` / ``-> body``
shape; it cannot establish that a law was executed by monadc.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import re

LAW_START = re.compile(r'^([ \t]*)law[ \t]+([^\n]+?)[ \t]*::[ \t]*Bool[ \t]*$')
LEGACY_BODY = re.compile(r'^[ \t]*->[ \t]*(?:\S|$)')


@dataclass(frozen=True)
class Violation:
    path: Path
    line: int
    declaration: str


def proof_sources(root: Path) -> list[Path]:
    """Only Derivation's owned files, never unrelated Core laws."""
    base = root / 'Logic'
    return sorted([base / 'Derivation.mon', *(base / 'Derivation').glob('*.mon')])


def find_legacy_laws(root: Path) -> list[Violation]:
    issues: list[Violation] = []
    for path in proof_sources(root):
        if not path.is_file():
            # Missing files are rejected by check_core_snapshot.py.
            continue
        lines = path.read_text(encoding='utf-8').splitlines()
        in_code = False
        for i, line in enumerate(lines):
            if line.strip() == ';;; Code:':
                in_code = True
                continue
            if not in_code or line.lstrip().startswith((';', '|')):
                continue
            declaration = LAW_START.match(line)
            if not declaration:
                continue
            if i + 1 < len(lines) and LEGACY_BODY.match(lines[i + 1]):
                issues.append(Violation(path.relative_to(root), i + 2,
                                        declaration.group(2).strip()))
    return issues


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=Path(__file__).resolve().parents[1])
    args = parser.parse_args()
    root = args.core.resolve()
    if not (root / 'Logic/Derivation.mon').is_file():
        print('FAIL [MISSING] Logic/Derivation.mon')
        return 1
    violations = find_legacy_laws(root)
    for issue in violations:
        print(f'FAIL [LAW-NULLARY] {issue.path}:{issue.line}: '
              f'{issue.declaration}: obsolete nullary -> body')
    if violations:
        print(f'FAIL: {len(violations)} legacy nullary law declarations')
        return 1
    print(f'SOURCE-STYLE: {len(proof_sources(root))} Derivation modules checked; '
          'NO Monad compilation or execution performed')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
