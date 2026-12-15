#!/usr/bin/env python3
"""Cycle 28 source preflight. NOT a substitute for Agda checking."""
from __future__ import annotations
from pathlib import Path
import argparse, re

REQUIRED = (
    'proofs/Cycle28/TypedContexts.agda',
    'Logic/Derivation/TypedContextMorphisms.mon',
    'docs/Derivation-Typed-Context-Morphisms.org',
    'tests/typed_telescope_reference.py',
    'tests/test_cycle28_typed_telescope.py',
    'tests/test_cycle28_source_contract.py',
    'tests/run_derivation_cycle28_native.sh',
)


def inspect(core: Path) -> list[str]:
    errors = [f'missing: {name}' for name in REQUIRED if not (core/name).is_file()]
    if errors:
        return errors
    agda = (core/REQUIRED[0]).read_text(encoding='utf-8')
    mon = (core/REQUIRED[1]).read_text(encoding='utf-8')
    paper = (core/REQUIRED[2]).read_text(encoding='utf-8')
    model = (core/REQUIRED[3]).read_text(encoding='utf-8')
    runner = (core/REQUIRED[6]).read_text(encoding='utf-8')
    executable = '\n'.join(line.split('--')[0] for line in agda.splitlines())
    if '{-# OPTIONS --safe --without-K #-}' not in agda:
        errors.append('missing Agda safe mode')
    for pattern in (r'\bpostulate\b',r'\bTERMINATING\b',r'\bNON_TERMINATING\b',
                    r'\btrustMe\b',r'\{!!\}',r'\?\d+\b'):
        if re.search(pattern, executable):
            errors.append('unsafe/incomplete executable Agda: ' + pattern)
    for marker in ('data Var : Ctx → Ty → Set', 'data Tm : Ctx → Ty → Set',
                   'Ren : Ctx → Ctx → Set','Sub : Ctx → Ctx → Set',
                   'lift-ren :','lift-sub :','rename :','subst :',
                   'rename-id :','subst-id :','(Γ ▻ A) (Δ ▻ A)',
                   'module Cycle28.TypedContexts where'):
        if marker not in agda:
            errors.append('missing intrinsic source declaration: ' + marker)
    for name in ('subst-id', 'rename-id'):
        if not re.search(r'(?m)^' + name + r'\s*:', agda):
            errors.append('missing Agda lemma declaration: ' + name)
    for name in ('TCMDoubleLiftQuestion','TCMCompositionQuestion'):
        if not re.search(r'(?m)^data ' + name + r'\s*::', mon):
            errors.append('missing Monad data declaration: ' + name)
    if not re.search(r'(?m)^def _independent_spine\s*\(', model):
        errors.append('independent telescope checker missing')
    for forbidden in ('TCMTrusted :','TCMAdmit :','TCMChecked :','TCMProof :'):
        if forbidden in mon:
            errors.append('untrusted Monad module mints authority: ' + forbidden)
    for marker in ('TCMQuestion','TCMDoubleLiftQuestion','TCMCompositionQuestion',
                   'TCMObservation','TCMObservedMismatch','UNTRUSTED',
                   ';;; Navigation:', ';;; III. Mathematical obligations (OPEN)'):
        if marker not in mon:
            errors.append('missing untrusted module interface: ' + marker)
    tree = mon.partition(';;; Navigation:')[2].partition(';;; Code:')[0]
    for line in tree.splitlines():
        if ' · ' in line or '─' in line:
            if not line.startswith('  ') or line.startswith('   '):
                errors.append('noncanonical two-space navigation margin')
    for marker in ('Γ','Δ','⊢','J','UNCHECKED','OPEN','intrinsically typed',
                   'independent','substitution preservation','Agda'):
        if marker not in paper:
            errors.append('paper lacks foundational detail: ' + marker)
    for marker in ('def review_spine(', 'def review_lift(',
                   'def review_double_lift(', 'def review_composition(',
                   '_primary_spine(', '_independent_spine(',
                   'ik.verify(', 'sk.check(', 'UNKNOWN','DISAGREEMENT',
                   'AGREED_TYPED','AGREED_REJECTED'):
        if marker not in model:
            errors.append('missing reference verification component: ' + marker)
    for marker in ('check_cycle28_typed_contexts.py','test_cycle28_typed_telescope.py',
                   'test_cycle28_source_contract.py','agda --safe --without-K',
                   'BLOCKED', 'exit 2'):
        if marker not in runner:
            errors.append('native gate missing: ' + marker)
    if not runner.rstrip().endswith('exit 2'):
        errors.append('gate must fail closed')
    return errors


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--core', type=Path, default=Path(__file__).resolve().parents[1])
    cfg = ap.parse_args()
    errors = inspect(cfg.core)
    for error in errors: print('FAIL:', error)
    if errors: raise SystemExit(1)
    print('CYCLE28 SOURCE READY (Agda and native theorem proofs remain UNCHECKED)')
