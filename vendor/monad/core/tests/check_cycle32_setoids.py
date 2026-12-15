#!/usr/bin/env python3
"""Cycle 32: enforce the untrusted finite/proof-valued setoid separation."""
from __future__ import annotations
import argparse
import re
from pathlib import Path

REQUIRED = (
    'prelude/Data/FiniteMap.mon', 'prelude/Data/DecidableSetoid.mon',
    'Logic/Derivation/SetoidHierarchy.mon',
    'proofs/Cycle32/Setoids.agda', 'docs/Derivation-Setoid-Hierarchy.org',
    'tests/finite_setoids_reference.py', 'tests/test_cycle32_setoids.py',
    'tests/check_cycle32_setoids.py', 'tests/test_cycle32_source_contract.py',
    'tests/run_derivation_cycle32_native.sh',
)
BASE_METHODS = ('finite-map-preimage-related?', 'finite-map-image-member-related?',
                'finite-map-respects-related?', 'finite-map-reflects-related?',
                'finite-map-surjective-related?')
SURFACE_METHODS = ('finite-setoid-reflexive?', 'finite-setoid-symmetric?',
                   'finite-setoid-transitive?', 'finite-setoid-valid?',
                   'finite-setoid-representative?', 'finite-setoid-class-count?',
                   'finite-setoid-refines?', 'finite-setoid-kernel',
                   'finite-setoid-respecting-map?', 'finite-setoid-embedding-map?',
                   'finite-setoid-surjective-map?', 'finite-setoid-equivalence-map?',
                   'compose-setoid-map-fin')


def inspect(core: Path) -> list[str]:
    failures = [f'missing {p}' for p in REQUIRED if not (core / p).is_file()]
    if failures:
        return failures
    base, surface, theory, agda, doc, runner = (
        (core / p).read_text('utf8') for p in
        (REQUIRED[0], REQUIRED[1], REQUIRED[2], REQUIRED[3], REQUIRED[4], REQUIRED[-1])
    )
    for name in BASE_METHODS:
        if not re.search(r'(?m)^method ' + re.escape(name) + r' ::', base):
            failures.append(f'missing base method {name}')
    for name in SURFACE_METHODS:
        if not re.search(r'(?m)^method ' + re.escape(name) + r' ::', surface):
            failures.append(f'missing setoid method {name}')
    if 'import Data.FiniteMap' not in surface or 'import Data.DecidableSetoid' in base:
        failures.append('acyclic ownership of relation algorithms broken')
    for marker in ('finite-setoid-reflexive? n related',
                   'finite-setoid-symmetric? n related',
                   'finite-setoid-transitive? n related',
                   'finite-map-respects-related? n f source-related target-related',
                   'finite-map-reflects-related? n f source-related target-related',
                   'finite-map-surjective-related? n m f target-related',
                   'finite-setoid-embedding-map? n m f source-related target-related',
                   'finite-setoid-surjective-map? n m f source-related target-related',
                   'finite-map-compose first second x',
                   'first-satisfying-from n Z'):
        if marker not in surface:
            failures.append(f'missing semantic delegation {marker}')
    for marker in ('if source-related x y',
                   'then target-related (f x) (f y)',
                   'if target-related (f x) (f y)',
                   'then source-related x y',
                   'all-fin m (y -> finite-map-image-member-related? n f target-related y)',
                   'related (f x) target'):
        if marker not in base:
            failures.append(f'missing relation-parametric semantics {marker}')
    for marker in ('record IsEquivalence', 'record Setoid', 'record Morphism',
                   'record Embedding', 'record Isomorphism',
                   'composeEmbedding', 'composeIsomorphism', 'isomorphismEmbedding',
                   'section', 'retraction', 'respect g (respect f p)',
                   '--safe --without-K'):
        if marker not in agda:
            failures.append('Agda proof candidate missing ' + marker)
    for marker in ('UNTRUSTED', 'quotient', 'kernel', 'Agda', 'Lean', 'OPEN',
                   'Cycle 31', 'Cycle 29', 'Cycle 30', 'first isomorphism'):
        if marker not in doc:
            failures.append('research documentation missing ' + marker)
    for source in (base, surface, theory, agda):
        if re.search(r'(?m)^\s*(postulate|axiom|admit|unsafeCast|{-#\s*TERMINATING)', source):
            failures.append('unsafe authority or unchecked claim')
    if re.search(r'(?m)^\s*(data|class|instance)\s+(Checked|Proof|KernelCertificate)\b', theory):
        failures.append('untrusted theory module creates trusted proof type')
    if not runner.rstrip().endswith('exit 2') or 'check_cycle32_setoids.py' not in runner:
        failures.append('native gate must be fail-closed')
    for module in (surface, theory):
        for line in module.partition(';;; Navigation:')[2].partition(';;; Code:')[0].splitlines():
            if ' · ' in line or '─' in line:
                if not line.startswith('  ') or line.startswith('   '):
                    failures.append('noncanonical two-space Unicode tree')
                    break
    return failures


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--core', type=Path, default=Path(__file__).resolve().parents[1])
    errors = inspect(ap.parse_args().core)
    for issue in errors:
        print('FAIL:', issue)
    if errors:
        raise SystemExit(1)
    print('CYCLE32 SOURCE READY — mechanical Agda/native proof checks still required')
