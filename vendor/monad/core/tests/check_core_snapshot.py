#!/usr/bin/env python3
"""Fail-closed, source-only integrity preflight for the derivation slice.

This does not execute monadc, establish type soundness, validate native proof
certificates, or run the complete Core test suite. Exit status 0 means only
that all named inputs and local static import dependencies are present.
"""
from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path
import re

MODULE_NAMES = (
    'Indexed', 'Judgment', 'Schema', 'Admissibility', 'Notation',
    'SymbolicSearch', 'ConcreteSearch', 'Refinement', 'Navigation',
    'Session', 'Unification', 'Elaboration', 'Substitution',
    'NaturalDeduction',
)
REQUIRED_SOURCES = ('Logic/Derivation.mon',) + tuple(
    f'Logic/Derivation/{name}.mon' for name in MODULE_NAMES
)
REQUIRED_DOCS = (
    'docs/Derivation-Admissibility.org',
    'docs/Derivation-Navigation.org',
    'docs/Derivation-Implementation-Readiness.org',
    'docs/Derivation-Session.org',
    'docs/Derivation-Refinement.org',
    'docs/Derivation-Foundations.org',
)
REQUIRED_FIXTURES = (
    'tests/derivation_cycle14_acceptance.mon',
    'tests/derivation_cycle14_unicode_schema.mon',
    'tests/derivation_cycle14_reject_axiom.mon',
    'tests/run_derivation_cycle14_native.sh',
    'tests/test_cycle15_navigation_reference.py',
    'tests/run_derivation_cycle18_native.sh',
    'tests/derivation_cycle18_acceptance.mon',
    'tests/derivation_cycle18_reject_postulate.mon',
)
IMPORT = re.compile(r'^import\s+([\w.]+)\s*$', re.MULTILINE)
MODULE = re.compile(r'^module\s+([\w.]+)\s+where\s*$', re.MULTILINE)


@dataclass(frozen=True)
class Finding:
    severity: str
    code: str
    message: str


def local_source(root: Path, module: str) -> Path | None:
    relative = Path(module.replace('.', '/') + '.mon')
    for candidate in (root / relative, root / 'prelude' / relative):
        if candidate.is_file():
            return candidate
    return None


def inspect(root: Path) -> list[Finding]:
    issues: list[Finding] = []
    for rel in REQUIRED_SOURCES + REQUIRED_DOCS + REQUIRED_FIXTURES:
        if not (root / rel).is_file():
            issues.append(Finding('FAIL', 'MISSING', rel))

    dependencies: dict[str, list[str]] = {}
    for rel in REQUIRED_SOURCES:
        source_file = root / rel
        if not source_file.is_file():
            continue
        source = source_file.read_text(encoding='utf-8')
        matches = MODULE.findall(source)
        expected = rel.removesuffix('.mon').replace('/', '.')
        if len(matches) != 1 or matches[0] != expected:
            issues.append(Finding('FAIL', 'MODULE',
                                  f'{rel}: expected {expected}, found {matches}'))
        imports = IMPORT.findall(source)
        dependencies[expected] = [dep for dep in imports if dep.startswith('Logic.Derivation')]
        for dep in imports:
            if local_source(root, dep) is None:
                issues.append(Finding('FAIL', 'IMPORT', f'{rel}: {dep}'))

    # Cyclic dependencies in the proof slice prevent a well-founded native
    # check order. The test does not infer soundness from a DAG.
    visiting: set[str] = set()
    visited: set[str] = set()
    def visit(mod: str, route: tuple[str, ...]) -> None:
        if mod in visiting:
            issues.append(Finding('FAIL', 'CYCLE', ' -> '.join(route + (mod,))))
            return
        if mod in visited:
            return
        visiting.add(mod)
        for dep in dependencies.get(mod, ()):
            if dep in dependencies:
                visit(dep, route + (mod,))
        visiting.remove(mod)
        visited.add(mod)
    for module in dependencies:
        visit(module, ())

    runner = root / 'tests/run_derivation_cycle14_native.sh'
    if runner.is_file():
        native = runner.read_text(encoding='utf-8')
        for mod in MODULE_NAMES:
            expected = f'core/Logic/Derivation/{mod}.mon'
            if expected not in native:
                issues.append(Finding('FAIL', 'NATIVE', f'gate missing {expected}'))
        if '"$CORE_MAKE" test-core' not in native:
            issues.append(Finding('FAIL', 'NATIVE', 'native gate lacks whole-Core stage'))

    # Historical files must never be silently deleted. The compiler's module
    # resolution policy decides if this duplicate is actually reachable.
    old_tuple = root / 'prelude/Data/old-Tuple.mon'
    if old_tuple.is_file() and 'module Data.Tuple where' in old_tuple.read_text(encoding='utf-8'):
        issues.append(Finding('WARN', 'HISTORICAL_DUPLICATE',
                              'prelude/Data/old-Tuple.mon declares Data.Tuple; '
                              'exclude it from compiler discovery or archive it outside Core'))
    return issues


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=Path(__file__).resolve().parents[1],
                        help='absolute or relative path to the core/ directory')
    args = parser.parse_args()
    root = args.core.resolve()
    findings = inspect(root)
    for f in findings:
        print(f'{f.severity} [{f.code}] {f.message}')
    failures = sum(f.severity == 'FAIL' for f in findings)
    if failures:
        print(f'FAIL: snapshot source integrity ({failures} failure(s)); native gate must not start')
        return 1
    print(f'SOURCE-COMPLETE: source snapshot complete ({len(REQUIRED_SOURCES)} required modules, '
          f'{len(REQUIRED_DOCS)} papers, {len(REQUIRED_FIXTURES)} gate fixtures); '
          'NO native compilation or proof certification performed')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
