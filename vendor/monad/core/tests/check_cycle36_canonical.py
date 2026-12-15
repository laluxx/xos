#!/usr/bin/env python3
"""Source-level guard for Cycle 36; cannot substitute for Monad/Agda checking."""
from pathlib import Path
import re
from constructor_signature_contract import constructor_present

REQUIRED = (
    'prelude/Data/Injection.mon',
    'prelude/Data/Embedding.mon',
    'tests/cycle36_direct_reference.py',
    'tests/test_cycle36_direct.py',
    'proofs/Cycle36/CanonicalInjection.agda',
    'docs/Derivation-Canonical-Injections.org',
    'tests/run_derivation_cycle36_native.sh',
)


def inspect(root: Path) -> list[str]:
    missing = [str(p) for p in REQUIRED if not (root / p).is_file()]
    if missing:
        return ['missing: ' + p for p in missing]
    injection, embedding, model, tests, agda, paper, gate = [
        (root / p).read_text(encoding='utf8') for p in REQUIRED
    ]
    problems = []
    def need(s, terms, label):
        for term in terms:
            if term not in s:
                problems.append(f'{label}: missing {term}')
    need(injection, (
        'data Injection 4 _↣_ :: Set → Set → Set',
        '(ConsFinInjection head _) FZ = head',
        'insert-index head (apply-injection tail i)',
        'if nat-less? m n then nil',
        'def xs (tabulate-vector n f)',
        'reify-image-vector? m xs',
        'if images-agree? n injection xs',
        'empty-injection-fin :',
        'puncture-image-vector? :',
        'puncture-image-vector? hole xs',
        'reify-image-vector? :',
        'direct-injection-fin? :',
        'm [] = empty-injection-fin m',
        '(S m) [head . tail] =',
        '| injection -> ConsFinInjection head injection',
    ), 'injection')
    if not constructor_present(injection, 'ConsFinInjection', 'Fin (S m) → Injection (Fin n) (Fin m) →'):
        problems.append('Injection: ConsFinInjection constructor signature absent')
    if re.search(r'(?m)^\s*(postulate|axiom|unsafeCast|admit)\b', injection + agda):
        problems.append('an unchecked axiom/cast was introduced')
    if re.search(r'(?:Unchecked|Arbitrary|Admit|Trust)Injection\s*:', injection):
        problems.append('Injection has an unchecked constructor')
    if 'search-structural-injection?' in injection or 'choose-structural-head?' in injection:
        problems.append('obsolete factorial search is still in the public owner')
    need(embedding, ('synthesize-injection-fin? n m f', '| injection -> AsEmbedding injection',
                     'cons-embedding :', 'AsEmbedding (ConsFinInjection head tail)'), 'embedding')
    need(model, ('def reify_direct', 'def reify_cons', "'UNKNOWN'", 'result.image != images'), 'model')
    need(agda, ('{-# OPTIONS --safe --without-K #-}', 'cons-injective',
                'skip-omits', 'skip-injective', 'cons-head', 'cons-tail',
                'cons-cong', 'OPEN:'), 'Agda')
    need(paper, ('pointwise', 'totality', 'untrusted', 'Agda', 'Cons'), 'paper')
    if not gate.rstrip().endswith('exit 2'):
        problems.append('native gate may report unverified success')
    return problems


if __name__ == '__main__':
    root=Path(__file__).resolve().parents[1]
    errors=inspect(root)
    for problem in errors:
        print('FAIL:',problem)
    if errors:
        raise SystemExit(1)
    print('Cycle 36 SOURCE READY; native compiler / Agda remain BLOCKED')
