#!/usr/bin/env python3
"""Cycle 26: fail-closed source/proof submission and trust-boundary preflight.

Only `agda` may establish successful typechecking. This scanner does not.
"""
from __future__ import annotations
import argparse
from pathlib import Path
import re

CONSTRUCTORS = ('var','sort','pi','lam','app','sigma','pair','fst','snd',
                'unit','star','id','reflᵀ','j','letin','ann')
REQUIRED = (
    'Logic/Derivation/StructuralInduction.mon',
    'docs/Derivation-Structural-Induction.org',
    'proofs/Cycle26/Structural.agda',
    'tests/cycle26_induction_reference.py',
    'tests/test_cycle26_induction_reference.py',
    'tests/test_cycle26_source_contract.py',
    'tests/run_derivation_cycle26_native.sh',
)


def inspect(core: Path) -> list[str]:
    errors = [f'missing required file: {p}' for p in REQUIRED if not (core/p).is_file()]
    if errors:return errors
    agda=(core/REQUIRED[2]).read_text(encoding='utf-8')
    mon=(core/REQUIRED[0]).read_text(encoding='utf-8')
    paper=(core/REQUIRED[1]).read_text(encoding='utf-8')
    gate=(core/REQUIRED[-1]).read_text(encoding='utf-8')
    # Remove comments before enforcing safety. Comments are not Agda programs.
    executable='\n'.join(line.split('--')[0] for line in agda.splitlines()
                         if not line.lstrip().startswith('{-#'))
    if '{-# OPTIONS --safe --without-K #-}' not in agda:
        errors.append('Agda source must enable --safe --without-K')
    for term in (r'\bpostulate\b', r'\bprimitive\b', r'\babstract\b',
                 r'\bTERMINATING\b', r'\bNON_TERMINATING\b',
                 r'\b{-#\s*FOREIGN', r'\{!!\}', r'\?\d*\b'):
        if re.search(term,executable):errors.append('unsafe or incomplete Agda source: '+term)
    for name in CONSTRUCTORS:
        d=re.search(r'^  '+re.escape(name)+r'\s*:',agda,re.M)
        r=re.search(r'^rename ρ '+(r'\(' if name not in ('unit','star') else '')
                    +re.escape(name)+r'\b',agda,re.M)
        s=re.search(r'^subst σ '+(r'\(' if name not in ('unit','star') else '')
                    +re.escape(name)+r'\b',agda,re.M)
        if not d or not r or not s:
            errors.append('constructor must be declared and traversed twice: '+name)
    for pattern in (
        r'data Term : Nat → Set where',
        r'j\s+: ∀ \{n\} → Term n → Term n → Term \(suc \(suc n\)\)',
        r'rename ρ \(j A x P b y p\)\s*= j [^\n]*',
        r'\(rename \(lift-ren \(lift-ren ρ\)\) P\)',
        r'\(subst \(lift-sub \(lift-sub σ\)\) P\)',
        r'^lift²-comp\s*:',
        r'^rename-id-general\s*:',
        r'^rename-comp-general\s*:',
        r'^subst-id-general\s*:',
        r'^rename-id\s*:',
        r'^rename-comp\s*:',
        r'^subst-id\s*:',
    ):
        if not re.search(pattern,agda,re.M):errors.append('missing structural proof obligation: '+pattern)
    for token in ('CMStructuralGoal','CMInductionObservation',
                  'CMAskRenamingIdentity','CMAskRenamingComposition',
                  'CMAskSubstitutionIdentity','UNTRUSTED',';;; Navigation:'):
        if token not in mon:errors.append('missing untrusted Monad surface: '+token)
    if re.search(r'(?m)^\s*(?:CM(?:Trusted|Admit|Proof|Checked)|admit|unsafe)\s*:',mon):
        errors.append('unjustified theorem or checked constructor')
    for token in ('UNCHECKED','BLOCKED','substitution','typing','J','Γ','⊢','↑↑',
                  'agda --safe --without-K'):
        if token not in paper:errors.append('missing research qualification: '+token)
    for token in ('run_derivation_cycle25_native.sh','check_cycle26_induction.py',
                  'agda --safe --without-K','BLOCKED','exit 2'):
        if token not in gate:errors.append('missing strict native gate: '+token)
    if not gate.rstrip().endswith('exit 2'):
        errors.append('native gate must end fail-closed with exit 2')
    for line in mon.partition(';;; Navigation:')[2].partition(';;; Code:')[0].splitlines():
        if ' · ' in line or '─' in line:
            if not line.startswith('  ') or line.startswith('   '):
                errors.append('unusual navigation indentation')
    return errors


def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1])
    args=ap.parse_args()
    errors=inspect(args.core)
    for error in errors: print('FAIL:',error)
    if errors:return 1
    print('CYCLE26 SOURCE READY: Agda UNVERIFIED unless independently typechecked')
    return 0

if __name__=='__main__':raise SystemExit(main())
