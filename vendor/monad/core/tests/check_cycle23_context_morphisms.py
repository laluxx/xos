#!/usr/bin/env python3
"""Static guard for Cycle 23's scope/J and formatting contracts (not compilation)."""
from __future__ import annotations
import argparse
from pathlib import Path
import re

REQUIRED = (
    'Logic/Derivation/ContextMorphisms.mon',
    'Logic/Derivation/Unification.mon',
    'docs/Derivation-Context-Morphisms.org',
    'tests/context_morphisms_reference.py',
    'tests/test_cycle23_context_morphisms.py',
    'tests/test_cycle23_source_contract.py',
    'tests/run_derivation_cycle23_native.sh',
)
GLYPHS = ('Γ','Δ','⊢','Π','Σ','λ','𝒰','Id','≡','↑','ρ','σ','↦','▷','Fin','J','↪')


def inspect(root: Path) -> list[str]:
    problems = []
    for name in REQUIRED:
        if not (root / name).is_file():
            problems.append('missing '+name)
    if problems:
        return problems
    src = (root/REQUIRED[0]).read_text()
    paper = (root/REQUIRED[2]).read_text()
    ref = (root/REQUIRED[3]).read_text()
    uni = (root/REQUIRED[1]).read_text()
    body = src.partition(';;; Code:')[2]
    if src.count(';;; Code:') != 1:
        problems.append('source section marker')
    if not re.search(r'^module Logic\.Derivation\.ContextMorphisms where$',body,re.M):
        problems.append('module identity')
    for expected in ('data CMRenaming :: Nat -> Nat -> Type',
                     'data CMSubstitution :: Nat -> Nat -> Type',
                     'CMConsRenaming  : Fin m -> CMRenaming n m -> CMRenaming (S n) m',
                     'CMConsSubstitution  : SCExpr m -> CMSubstitution n m -> CMSubstitution (S n) m',
                     'method lookup-renaming ::',
                     'method lift-renaming ::',
                     'method identity-renaming ::',
                     'method compose-renaming ::',
                     'method rename-expression ::',
                     'method lookup-substitution ::',
                     'method lift-substitution ::',
                     'method identity-substitution ::',
                     'method compose-substitution ::',
                     'method substitute-expression ::'):
        if expected not in body:
            problems.append('source missing '+expected)
    for pattern in (
        r'\(lift-renaming \(lift-renaming rho\)\) motive',
        r'\(lift-substitution \(lift-substitution sigma\)\) motive',
        r'CMConsRenaming FZ \(shift-renaming rho\)',
        r'CMConsSubstitution \(SCVariable FZ\) \(shift-substitution sigma\)',
    ):
        if re.search(pattern, body) is None:
            problems.append('binder lifting '+pattern)
    cases=('SCVariable','SCSort','SCProduct','SCLambda','SCApplication','SCSum',
           'SCPair','SCFirst','SCSecond','SCUnit','SCStar','SCIdentity',
           'SCReflexivity','SCJ','SCLet','SCAnnotation')
    for method in ('rename-expression','substitute-expression'):
        start=body.index('method '+method+' ::')
        end=body.find('\n\n\n;;;',start)
        segment=body[start:end if end!=-1 else len(body)]
        for constructor in cases:
            if not re.search(r'^  [^\n]*\b'+constructor+r'\b',segment,re.M):
                problems.append(method+' missing constructor '+constructor)
    if re.search(r'^  (?:CMAdmit|CMProof|TrustMe|CMUnsafeCast)\s*:',body,re.M):
        problems.append('unchecked authority')
    for glyph in GLYPHS:
        if glyph not in paper:
            problems.append('paper missing '+glyph)
    for key in ('typed_substitution(', 'typing_transport(', 'lift_typed(',
                'compose_substitution(', 'compose_renaming(', 'def _rebuild('):
        if key not in ref:
            problems.append('reference missing '+key)
    for line in uni.splitlines():
        if re.search(r'^\s+next >= 0 and distinct-declarations',line):
            problems.append('stale inline conjunction')
    if not re.search(r'^\s+and all-declared\?\s+next declarations$',uni,re.M):
        problems.append('preferred aligned leading and missing')
    # Scope *all* Derivation documentation nav trees, not the code itself.
    for file in (root/'Logic/Derivation').glob('*.mon'):
        contents=file.read_text()
        nav=contents.partition(';;; Navigation:')[2].partition(';;; Code:')[0]
        if not nav:continue
        for line in nav.splitlines():
            if ' · ' in line or re.search(r'[├└│]─',line):
                if not line.startswith('  ') or line.startswith('   '):
                    problems.append('navigation indentation '+file.name)
    return problems


def main() -> int:
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1])
    args=parser.parse_args()
    failures=inspect(args.core)
    for failure in failures:print('FAIL',failure)
    if failures:return 1
    print('CYCLE23 SOURCE READY: scope morphisms, consistent navigation style, native kernel unverified')
    return 0


if __name__=='__main__':raise SystemExit(main())
