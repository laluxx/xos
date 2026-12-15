#!/usr/bin/env python3
"""Cycle 31: checks shared finite-map ownership, public APIs, and trust boundary.

Source structure is not a substitute for typechecking or observational
 equivalence. The executable oracle tests live in test_cycle31_algebra.py.
"""
from __future__ import annotations
import argparse
import re
from pathlib import Path

REQUIRED = (
    'prelude/Data/FiniteMap.mon', 'prelude/Data/Injection.mon',
    'prelude/Data/Embedding.mon', 'docs/Derivation-Finite-Map-Algebra.org',
    'tests/test_cycle31_algebra.py', 'tests/test_cycle31_source_contract.py',
    'tests/run_derivation_cycle31_native.sh',
)

PUBLIC_INJECTION = ('partial-injective-fin?', 'total-fin?',
                    'total-injective-fin?', 'injective-fin?',
                    'preimage-partial-fin?', 'preimage-fin?', 'compose-injection-fin')
PUBLIC_EMBEDDING = ('identity-embedding-fin', 'weaken-embedding-fin',
                    'shift-embedding-fin', 'skip-embedding-fin',
                    'left-embedding-fin', 'right-embedding-fin',
                    'lift-embedding-fin', 'compose-embedding-fin',
                    'surjective-fin?', 'bijective-fin?', 'image-member-fin?',
                    'image-cardinality-fin', 'outside-image-fin?',
                    'inverse-bijection-fin?', 'exists-embedding-fin?',
                    'pigeonhole-obstruction-fin?')
PUBLIC_FINITE = ('finite-map-total?', 'finite-map-partial-injective?',
                 'finite-map-injective?', 'finite-map-preimage-partial?',
                 'finite-map-preimage?', 'finite-map-image-member?',
                 'finite-map-surjective?', 'finite-map-image-cardinality',
                 'finite-map-bijective?', 'finite-map-inverse-bijection?',
                 'finite-map-compose')


def inspect(core: Path) -> list[str]:
    errors = [f'missing {name}' for name in REQUIRED if not (core / name).is_file()]
    if errors:
        return errors
    base = (core / REQUIRED[0]).read_text('utf-8')
    injection = (core / REQUIRED[1]).read_text('utf-8')
    embedding = (core / REQUIRED[2]).read_text('utf-8')
    doc = (core / REQUIRED[3]).read_text('utf-8')
    runner = (core / REQUIRED[-1]).read_text('utf-8')
    for name, source in [('FiniteMap', base), ('Injection', injection), ('Embedding', embedding)]:
        for line in source.partition(';;; Navigation:')[2].partition(';;; Code:')[0].splitlines():
            if ' · ' in line or '─' in line:
                if not line.startswith('  ') or line.startswith('   '):
                    errors.append(f'noncanonical Unicode tree: {name}')
    for name in PUBLIC_FINITE:
        if not re.search(r'(?m)^method ' + re.escape(name) + r' ::', base):
            errors.append('missing finite-map operator: ' + name)
    for source, names, where in ((injection, PUBLIC_INJECTION, 'Injection'),
                                 (embedding, PUBLIC_EMBEDDING, 'Embedding')):
        for name in names:
            if not re.search(r'(?m)^method ' + re.escape(name) + r' ::', source):
                errors.append(f'missing {where} API: {name}')
        if 'import Data.FiniteMap' not in source:
            errors.append(f'{where} must delegate through Data.FiniteMap')
        executable = '\n'.join(line for line in source.partition(';;; Code:')[2].splitlines()
                               if not line.lstrip().startswith(('|', ';;;')))
        # Structural snapshot reification may quantify over Fin n to
        # compare a witness with its immutable image vector. The legacy
        # bounded observation facade must still delegate all collision,
        # preimage and cardinality algorithms to Data.FiniteMap.
        legacy = executable.split('method puncture-image-vector?', 1)[0] if where == 'Injection' else executable
        if 'first-satisfying-from' in legacy or re.search(r'\ball-fin\b', legacy):
            errors.append(f'{where} duplicates bounded observational logic')
    if 'import Data.Injection' in base or 'import Data.Embedding' in base:
        errors.append('cyclic dependency: base must remain independent')
    # Semantic anchor points are cross-checked by separate executable tests.
    for marker in ('all-fin n', 'all-fin m', 'fold-fin m',
                   'if eq? image-x image-y then eq? x y else True',
                   'if eq? (f x) (f y) then eq? x y else True',
                   'first-satisfying-from n Z',
                   'finite-map-image-member? n f target',
                   'if finite-map-bijective? n m f',
                   'then finite-map-preimage? n f target',
                   'else nil', 'second (first x)'):
        if marker not in base:
            errors.append('missing shared finite-map condition: ' + marker)
    surjective_block = re.search(
        r'(?ms)^method finite-map-surjective\? ::.*?(?=^method |^;;; |\Z)', base)
    if (not surjective_block or
            'all-fin m (target -> finite-map-image-member? n f target)' not in surjective_block.group(0)):
        errors.append('legacy surjectivity must quantify over its codomain')
    for method in ('finite-map-preimage-partial?', 'finite-map-preimage?'):
        block = re.search(r'(?ms)^method ' + re.escape(method) +
                          r' ::.*?(?=^method |^;;; |\Z)', base)
        if not block or 'first-satisfying-from n Z' not in block.group(0):
            errors.append('legacy preimage search is no longer bounded: ' + method)
    for marker in ('finite-map-partial-injective? n f', 'finite-map-total? n f',
                   'finite-map-preimage? n f target', 'finite-map-compose first second index'):
        if marker not in injection:
            errors.append('Injection no longer delegates: ' + marker)
    for marker in ('finite-map-surjective? n m f',
                   'finite-map-image-member? n f target',
                   'finite-map-image-cardinality n m f',
                   'if bijective-fin? n m f', 'and surjective-fin? n m f',
                   'finite-map-compose first second index'):
        if marker not in embedding:
            errors.append('Embedding no longer delegates: ' + marker)
    for source in (base, injection, embedding):
        if re.search(r'(?m)^\s*(postulate|axiom|admit|unsafeCast)\b', source):
            errors.append('untrusted proof authority or unsafe primitive in finite layer')
    for marker in ('im(f)', 'g ∘ f', 'pigeonhole', 'OPEN', 'UNTRUSTED',
                   'Cycle 28', 'partial', 'surjective', 'bijective', 'Agda', 'Lean'):
        if marker not in doc:
            errors.append('math/research document missing: ' + marker)
    if not runner.rstrip().endswith('exit 2') or 'check_cycle31_refactor.py' not in runner:
        errors.append('native gate must fail closed and check the source')
    return errors


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core', type=Path, default=Path(__file__).resolve().parents[1])
    issues = inspect(parser.parse_args().core)
    for issue in issues:
        print('FAIL:', issue)
    if issues:
        raise SystemExit(1)
    print('CYCLE31 SOURCE READY — compiler semantics and kernel proof obligations OPEN')
