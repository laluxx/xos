#!/usr/bin/env python3
"""Fail-closed source contract for the Agda-like core and finite snapshot API.

Source conformity is not native compilation, termination checking, or a proof.
"""
from pathlib import Path
import re
from constructor_signature_contract import constructor_present

FILES = (
    'prelude/Data/Fin.mon',
    'prelude/Data/Vec.mon',
    'prelude/Data/Injection.mon',
    'prelude/Data/Embedding.mon',
    'proofs/Cycle37/Puncture.agda',
    'docs/Derivation-Canonical-Vector-Reification.org',
    'tests/cycle37_vector_reference.py',
    'tests/test_cycle37_vector.py',
    'tests/run_derivation_cycle37_native.sh',
)


def inspect(core: Path) -> list[str]:
    missing = [p for p in FILES if not (core/p).is_file()]
    if missing:
        return ['missing file ' + p for p in missing]
    fin, vec, inj, emb, agda, paper, model, tests, gate = [
        (core/p).read_text('utf8') for p in FILES
    ]
    errors = []
    def require(content, markers, what):
        for m in markers:
            if m not in content:
                errors.append(f'{what}: missing {m}')
    require(fin, ('module Data.Fin', 'remove-index? :',
                  'FZ FZ                 = nil',
                  'remove-index? hole value', 'insert-index'), 'Fin')
    require(vec, ('module Data.Vec', 'vector-entry :',
                  '[x . _] FZ      = x',
                  '[_ . xs] (FS i) = vector-entry xs i'), 'Vec')
    require(inj, ('data Injection 4 _↣_ :: Set → Set → Set',
                  '(ConsFinInjection head tail) (FS i) =',
                  'puncture-image-vector? :',
                  'remove-index? hole x',
                  'puncture-image-vector? hole xs',
                  'reify-image-vector? :',
                  'm [] = empty-injection-fin m',
                  '(S m) [head . tail] =',
                  '| injection -> ConsFinInjection head injection',
                  'def xs (tabulate-vector n f)',
                  'if images-agree? n injection xs',
                  'n m f = synthesize-injection-fin? n m f'), 'Injection')
    if not constructor_present(inj, 'ConsFinInjection', 'Fin (S m)'):
        errors.append('Injection: missing ConsFinInjection typed constructor')
    require(emb, ('data Embedding 4 _↝_ :: Set → Set → Set',
                  'synthesize-injection-fin? n m f',
                  '| injection -> AsEmbedding injection'), 'Embedding')
    require(agda, ('{-# OPTIONS --safe --without-K #-}',
                   'module Cycle37.Puncture',
                   'remove fzero fzero h≢x = ⊥-elim',
                   'skip-remove :',
                   'remove-skip :',
                   'remove-unique :'), 'Agda')
    require(model, ('def puncture(', 'def reify_images(',
                    'def snapshot_and_reify(', 'witness.image != images'), 'Reference')
    require(paper, ('Agda', 'partial inverse', 'immutable',
                    'no fallback', 'totality', 'native'), 'Paper')
    if not re.search(r'(?m)^remove-skip\s*:', agda) or not re.search(r'(?m)^skip-remove\s*:', agda):
        errors.append('Agda: actual top-level inverse laws are missing')
    if 'remove-head-nonempty' in inj or 'return FZ as a fallback' in inj:
        errors.append('Injection: fabricated inverse fallback is forbidden')
    if '[] _ -> error' in vec or 'error "vector-entry:' in vec:
        errors.append('Vec: impossible index must not throw')
    if 'not? (finite-map-injective? n f)' in inj:
        errors.append('Injection: input closure cannot be re-evaluated for validation')
    if re.search(r'(?m)^\s*(postulate|axiom|admit|unsafeCast|trustMe)\b', agda + inj):
        errors.append('untrusted authority or admitted axiom')
    if re.search(r'(Unchecked|Arbitrary|Unsafe)Injection\s*:', inj):
        errors.append('unchecked injection constructor')
    if not gate.rstrip().endswith('exit 2'):
        errors.append('native gate may claim success without compiler/kernel evidence')
    return errors


if __name__ == '__main__':
    root = Path(__file__).resolve().parents[1]
    errors = inspect(root)
    for e in errors:
        print('FAIL:',e)
    if errors:
        raise SystemExit(1)
    print('CYCLE 37 SOURCE READY · Agda and native certification still blocked')
