#!/usr/bin/env python3
"""Cycle 25 source contracts: dual open-judgment reviewers, no authority escape."""
from __future__ import annotations
import argparse
import ast
from pathlib import Path
import re

REQUIRED = (
    'Logic/Derivation/Preservation.mon',
    'docs/Derivation-Preservation.org',
    'tests/typed_preservation_reference.py',
    'tests/test_cycle25_preservation.py',
    'tests/test_cycle25_source_contract.py',
    'tests/run_derivation_cycle25_native.sh',
)


def inspect(core: Path) -> list[str]:
    errs = [f'missing {name}' for name in REQUIRED if not (core/name).is_file()]
    if errs:return errs
    src = (core/REQUIRED[0]).read_text()
    paper = (core/REQUIRED[1]).read_text()
    ref = (core/REQUIRED[2]).read_text()
    runner = (core/REQUIRED[-1]).read_text()
    if src.count(';;; Code:') != 1 or 'module Logic.Derivation.Preservation where' not in src:
        errs.append('missing source module/code boundary')
    for label in ('CMAskTransport','CMAskComposition','CMPending',
                  'CMObservedPreserved','CMObservedRejected','CMObservedMismatch','CMUnknown'):
        if label not in src:errs.append('missing observation/question '+label)
    for glyph in ('Γ','Δ','Θ','Π','Σ','𝒰','Id','⊢','↑↑','≡','J','σ','τ','λ'):
        if glyph not in paper:errs.append('missing mathematical glyph '+glyph)
    for statement in ('no theorem certificate','not a completed metatheory',
                      'not a theorem', 'independent checker'):
        if statement.lower() not in (paper+src).lower():
            errs.append('missing trust boundary '+statement)
    if re.search(r'^\s*(?:CM(?:Admit|Trusted|Unsafe|Proof)|admit|unsafe)\s*:',src,re.M):
        errs.append('unjustified authority constructor')
    for name in ('def _second_substitute(', 'def _primary_transport(',
                 'def _independent_transport(', 'def review_transport(',
                 'def review_composition(', "'DISAGREEMENT'", "'UNKNOWN'"):
        if name not in ref:errs.append('missing executable differential gate '+name)
    tree = ast.parse(ref)
    if not any(isinstance(x,ast.FunctionDef) and x.name=='_second_substitute' for x in ast.walk(tree)):
        errs.append('missing independent tuple substitution')
    for name in ('run_derivation_cycle24_native.sh','exit 2',
                 'check_cycle25_preservation.py','BLOCKED'):
        if name not in runner:errs.append('native fail-closed runner missing '+name)
    for path in (core/'Logic/Derivation').glob('*.mon'):
        nav=path.read_text().partition(';;; Navigation:')[2].partition(';;; Code:')[0]
        for line in nav.splitlines():
            if ' · ' in line or re.search(r'[├└│]─',line):
                if not line.startswith('  ') or line.startswith('   '):
                    errs.append('unaligned navigation '+path.name)
    return errs


def main() -> int:
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1])
    args=p.parse_args()
    failures=inspect(args.core)
    for e in failures:print('FAIL:',e)
    if failures:return 1
    print('CYCLE25 SOURCE READY: finite dual typed transport; universal proof/native authority NOT VERIFIED')
    return 0

if __name__=='__main__':raise SystemExit(main())
