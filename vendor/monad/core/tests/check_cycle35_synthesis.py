#!/usr/bin/env python3
"""Cycle 35 syntax/source contract; never a substitute for a Monad typechecker."""
from pathlib import Path
import re
import argparse

REQUIRED = (
    'prelude/Data/Injection.mon',
    'prelude/Data/Embedding.mon',
    'prelude/Data/FiniteMap.mon',
    'proofs/Cycle35/FiniteSearch.agda',
    'docs/Derivation-Finite-Synthesis.org',
    'tests/cycle35_native_synthesis_reference.py',
    'tests/test_cycle35_native_synthesis.py',
    'tests/check_cycle35_synthesis.py',
    'tests/test_cycle35_source_contract.py',
    'tests/run_derivation_cycle35_native.sh',
)


def inspect(root: Path) -> list[str]:
    errors = [f'missing {relative}' for relative in REQUIRED if not (root / relative).is_file()]
    if errors:
        return errors
    src, embedding, finmap, agda, paper, model, tests, check, contract, gate = (
        (root / p).read_text(encoding='utf8') for p in REQUIRED
    )
    # Cycle 37 supersedes the Cycle 36 fallback by snapshotting Vec images
    # and puncturing them with an optional inverse. These contracts follow
    # the current owner without blessing the historical implementation.
    for needle in (
        'data Injection :: Type -> Type -> Type',
        'ConsFinInjection : Fin (S m) -> Injection (Fin n) (Fin m) ->',
        '(ConsFinInjection head _) FZ -> head',
        'insert-index head (apply-injection tail i)',
        'method synthesize-injection-fin? :: (n : Nat) -> (m : Nat) ->',
        'if nat-less? m n then nil',
        'def xs (tabulate-vector n f)',
        'reify-image-vector? m xs',
        'if images-agree? n injection xs',
        'method empty-injection-fin ::',
        'method puncture-image-vector? ::',
        'puncture-image-vector? hole xs',
        'method reify-image-vector? ::',
        'method direct-injection-fin? ::',
        'remove-index? hole x',
        '| injection -> ConsFinInjection head injection',
        'method preimage-structural-fin? ::',
        'finite-map-preimage? n (apply-injection injection) target',
    ):
        if needle not in src:
            errors.append('Injection source contract broken: ' + needle)
    for needle in (
        'data Embedding :: Type -> Type -> Type',
        'method synthesize-embedding-fin? ::',
        'synthesize-injection-fin? n m f',
        '| injection -> AsEmbedding injection',
    ):
        if needle not in embedding:
            errors.append('Embedding proof-wrapper contract broken: ' + needle)
    # Different witnesses are never fabricated by a loose Bool-to-GADT
    # conversion; the actual constructor and evaluator must be present.
    if '(ConsFinInjection head tail) (FS i)' not in src or '| injection -> ConsFinInjection head injection' not in src:
        errors.append('canonical Cons must be constructed and interpreted')
    if 'method finite-map-injective? ::' not in finmap:
        errors.append('shared finite-map validation missing')
    if re.search(r'(?:Unchecked|Arbitrary|Admit|Trust)Injection\s*:', src):
        errors.append('unchecked Injection GADT constructor')
    if 'synthesize-injection-fin?' in src.split('module Data.Injection', 1)[1].split(']', 1)[0] and 'IdentityInjection' not in src:
        errors.append('Injection owner or exports invalid')
    for txt in (src, embedding, agda):
        if re.search(r'(?m)^\s*(postulate|axiom|admit|unsafeCast)\b', txt):
            errors.append('new unchecked proof authority')
    for marker in (
        '{-# OPTIONS --safe --without-K #-}',
        'empty-injection (suc m)',
        'empty-pointwise-unique f g ()',
        'Injection.injective (interpret term)',
        'OPEN:'):
        if marker not in agda:
            errors.append('Agda proof contract missing: ' + marker)
    for marker in ('factorial', 'typed context', 'UNTRUSTED', 'Agda'):
        if marker.lower() not in paper.lower():
            errors.append('math paper missing: ' + marker)
    for marker in ('def enumerate_witnesses', "'UNKNOWN'", 'from finite_injection_synthesis_reference'):
        if marker not in model:
            errors.append('independent search model missing: ' + marker)
    if not gate.rstrip().endswith('exit 2'):
        errors.append('native gate must fail closed')
    return errors


if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('--core', type=Path, default=Path(__file__).resolve().parents[1])
    args = p.parse_args()
    errors = inspect(args.core)
    for error in errors:
        print('FAIL:', error)
    if errors:
        raise SystemExit(1)
    print('CYCLE35 SOURCE READY — native and Agda proof checking remain BLOCKED')
