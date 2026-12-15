#!/usr/bin/env python3
"""Cycle 27 safe source submission preflight; not an Agda typechecker."""
from __future__ import annotations
import argparse
import re
from pathlib import Path

REQUIRED=(
 'proofs/Cycle26/Structural.agda',
 'proofs/Cycle27/Fusion.agda',
 'Logic/Derivation/SubstitutionFusion.mon',
 'docs/Derivation-Substitution-Fusion.org',
 'tests/cycle27_fusion_reference.py',
 'tests/test_cycle27_fusion.py',
 'tests/test_cycle27_source_contract.py',
 'tests/run_derivation_cycle27_native.sh',
)
PROOFS=('pre-sub-general','post-ren-general','post-sub-general')
CONSTRUCTORS=('var i','sort ℓ','pi A B','lam A t','app f x','sigma A B',
              'pair x y S','fst q','snd q','unit','star','id A x y',
              'reflᵀ A x','j A x P b y q','letin A x t','ann t A')


def inspect(core:Path)->list[str]:
    errors=[f'missing file: {x}' for x in REQUIRED if not (core/x).is_file()]
    if errors:return errors
    agda=(core/REQUIRED[1]).read_text(encoding='utf-8')
    mon=(core/REQUIRED[2]).read_text(encoding='utf-8')
    doc=(core/REQUIRED[3]).read_text(encoding='utf-8')
    gate=(core/REQUIRED[7]).read_text(encoding='utf-8')
    executable='\n'.join(x.split('--')[0] for x in agda.splitlines()
                          if not x.lstrip().startswith('{-#'))
    if '{-# OPTIONS --safe --without-K #-}' not in agda:
        errors.append('Agda safe option missing')
    for pattern in (r'\bpostulate\b',r'\bprimitive\b',r'\babstract\b',
                    r'\bTERMINATING\b',r'\bNON_TERMINATING\b',
                    r'\{!!\}',r'\?\d*\b',r'\btrustMe\b'):
        if re.search(pattern,executable):errors.append('unsafe/incomplete: '+pattern)
    if 'open import Cycle26.Structural' not in agda:
        errors.append('Cycle 26 structural base not imported')
    for name in PROOFS:
        if not re.search(r'(?m)^'+re.escape(name)+r'\s*:',agda):
            errors.append('missing declaration: '+name)
        for pattern in CONSTRUCTORS:
            # Name, three maps, pointwise hypothesis, then each constructor.
            if not re.search(r'(?m)^'+re.escape(name)+r' \S+ \S+ \S+ p '+
                             (r'\('+re.escape(pattern)+r'\)' if pattern not in ('unit','star')
                              else re.escape(pattern))+r'\s*(?:=|\n)',agda):
                errors.append(f'missing recursive case: {name} / {pattern}')
    for text in (
        'pre-sub-lift p (fsuc i) = cong (rename fsuc) (p i)',
        'post-ren-lift {ρ = ρ} {σ = σ} p (fsuc i) =',
        'post-sub-lift {σ = σ} {τ = τ} p (fsuc i) =',
        'pre-sub fsuc (lift-sub τ) (σ i)',
        'post-sub-lift (post-sub-lift p)',
        'pre-sub-lift (pre-sub-lift p)',
        'post-ren-lift (post-ren-lift p)',
        'post-sub-lift (post-sub-lift p)',
        'rename-as-sub :',
        'module Cycle27.Fusion where',
    ):
        if text not in agda:errors.append('missing fusion proof component: '+text)
    # The J induction step must occur exactly once per fusion scheme,
    # with recursively lifted environments AND a proof-relevant motive.
    for name,lift in (('pre-sub-general','pre-sub-lift'),
                      ('post-ren-general','post-ren-lift'),
                      ('post-sub-general','post-sub-lift')):
        start=agda.find(name+' σ') if name!='pre-sub-general' else agda.find(name+' ρ')
        ptn=re.search(r'(?m)^'+name+r' \S+ \S+ \S+ p \(j A x P b y q\)\n(.*?) = refl',agda,re.S)
        if not ptn or f'({lift} ({lift} p)) P' not in ptn.group(1):
            errors.append('J motive double binder proof missing: '+name)
    for name in ('CMFusionQuestion','CMFusionObservation','CMAskPreSub',
                 'CMAskPostRen','CMAskPostSub','UNTRUSTED',';;; Navigation:'):
        if name not in mon:errors.append('missing untrusted module interface: '+name)
    if re.search(r'(?m)^\s*(?:CMTrusted|CMAdmit|CMChecked|CMProof|unsafe|admit)\s*:',mon):
        errors.append('untrusted surface tried to mint proof authority')
    for marker in ('UNCHECKED','Γ','⊢','J','double','Agda','post-sub',
                   'proof candidate','OPEN'):
        if marker not in doc:errors.append('research doc missing: '+marker)
    for marker in ('check_cycle27_fusion.py','test_cycle27_fusion.py',
                   'run_derivation_cycle26_native.sh','agda --safe --without-K',
                   'BLOCKED','exit 2'):
        if marker not in gate:errors.append('native gate missing: '+marker)
    if not gate.rstrip().endswith('exit 2'):
        errors.append('native gate must fail closed (exit 2)')
    for line in mon.partition(';;; Navigation:')[2].partition(';;; Code:')[0].splitlines():
        if ' · ' in line or '─' in line:
            if not line.startswith('  ') or line.startswith('   '):
                errors.append('noncanonical two-space navigation margin')
    return errors

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1])
    args=parser.parse_args()
    errs=inspect(args.core)
    for e in errs:print('FAIL:',e)
    if errs:raise SystemExit(1)
    print('CYCLE27 SOURCE READY: Agda proof candidates remain UNCHECKED')
