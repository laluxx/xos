#!/usr/bin/env python3
"""Cycle 34 lexical source/integrity gate (NOT a native type checker)."""
import argparse
import re
from pathlib import Path

REQUIRED=(
 'prelude/Data/Injection.mon','prelude/Data/Embedding.mon',
 'prelude/Data/Fin.mon','proofs/Cycle34/StructuralFinite.agda',
 'docs/Derivation-Structural-Completeness.org',
 'tests/finite_injection_synthesis_reference.py',
 'tests/test_cycle34_structural_completeness.py',
 'tests/check_cycle34_structural_completeness.py',
 'tests/test_cycle34_source_contract.py',
 'tests/run_derivation_cycle34_native.sh',
)

def inspect(root:Path)->list[str]:
    errors=[f'missing {f}' for f in REQUIRED if not (root/f).is_file()]
    if errors:return errors
    i,e,fin,agda,doc,py,tests,check,contract,runner=( (root/p).read_text('utf8') for p in REQUIRED)
    for m in ('SwapFinInjection : Fin n -> Fin n -> Injection (Fin n) (Fin n)',
              'LiftFinInjection : Injection (Fin n) (Fin m) ->',
              '(SwapFinInjection first second) x -> swap-index first second x',
              '(LiftFinInjection _) FZ -> FZ',
              '(LiftFinInjection injection) (FS i) ->',
              'FS (apply-injection injection i)',
              'ComposeInjection : Injection a b -> Injection b c -> Injection a c',
              'IdentityInjection : Injection a a'):
        if m not in i:errors.append('lost GADT soundness: '+m)
    for m in ('method swap-embedding ::', 'AsEmbedding (SwapFinInjection first second)',
              'method lift-embedding ::', 'AsEmbedding (LiftFinInjection injection)',
              'AsEmbedding (SkipFinInjection hole)', 'AsEmbedding WeakenFinInjection',
              'AsEmbedding ShiftFinInjection', 'method lift-embedding-fin ::'):
        if m not in e:errors.append('Embedding no longer delegates: '+m)
    if 'define swap-index ::' not in fin:errors.append('missing canonical finite transposition')
    if 'module Data.Injection' not in i or 'data Injection :: Type -> Type -> Type' not in i:
        errors.append('module owner no longer Injection')
    if 'module Data.Embedding' not in e or 'data Embedding :: Type -> Type -> Type' not in e:
        errors.append('module owner no longer Embedding')
    if 'import Data.Embedding' in i:errors.append('cyclic mapping dependency')
    for txt in (i,e,agda):
        if re.search(r'(?m)^\s*(postulate|axiom|admit|unsafeCast)\b',txt):
            errors.append('unchecked proof authority in source')
        if re.search(r'(?m)^\s*\w+\s*:\s*\(a\s*->\s*b\)\s*->\s*Injection',txt):
            errors.append('unchecked arbitrary mapping constructor')
    for m in ('{-# OPTIONS --safe --without-K #-}', 'lift-injective', 'successor-injective',
              'Permutation :', 'interpret (Compose f g)', 'OPEN:'):
        if m not in agda:errors.append('mechanization submission missing: '+m)
    for m in ('synthesize','undo_transposition','compose(lift(base), swap(codomain, 0, y0))',
              'len(set(images)) != len(images)'):
        if m not in py:errors.append('reference synthesis missing: '+m)
    for m in ('finite completeness', 'dependent', 'OPEN', 'UNTRUSTED'):
        if m.lower() not in doc.lower():errors.append('paper omits limitation: '+m)
    if not runner.rstrip().endswith('exit 2'):
        errors.append('native gate must not claim success')
    return errors

if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1]); a=parser.parse_args()
    issues=inspect(a.core)
    for issue in issues:print('FAIL',issue)
    if issues:raise SystemExit(1)
    print('CYCLE34 SOURCE READY — Monad/Agda kernels unverified')
