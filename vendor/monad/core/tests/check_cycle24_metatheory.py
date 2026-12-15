#!/usr/bin/env python3
"""Fail-closed Cycle 24 source/integration contract; not native compilation."""
from __future__ import annotations
from pathlib import Path
import argparse
import re

REQUIRED = (
    'Logic/Derivation/Metatheory.mon',
    'docs/Derivation-Metatheory.org',
    'tests/structural_laws_reference.py',
    'tests/typed_reduction_reference.py',
    'tests/test_cycle24_structural_laws.py',
    'tests/test_cycle24_typed_reduction.py',
    'tests/test_cycle24_source_contract.py',
    'tests/run_derivation_cycle24_native.sh',
)


def inspect(root: Path) -> list[str]:
    errors=[]
    for name in REQUIRED:
        if not (root/name).is_file():errors.append('missing '+name)
    if errors:return errors
    src=(root/REQUIRED[0]).read_text()
    paper=(root/REQUIRED[1]).read_text()
    law=(root/REQUIRED[2]).read_text()
    reductions=(root/REQUIRED[3]).read_text()
    run=(root/REQUIRED[7]).read_text()
    if 'module Logic.Derivation.Metatheory where' not in src:
        errors.append('missing metatheory module identity')
    if src.count(';;; Code:')!=1:
        errors.append('invalid code section')
    for word in ('CMLawQuestion','CMObservation','CMRootRule',
                 'CMNotEvaluated','CMFiniteAgreement','CMUndetermined',
                 'CMSubstitutionCompositionQuestion','CMIdentityBeta'):
        if word not in src:errors.append('missing source concept '+word)
    for glyph in ('Γ','Δ','⊢','Π','Σ','λ','𝒰','Id','≡','↑','ρ','σ','▷','J','↦'):
        if glyph not in paper:errors.append('paper missing '+glyph)
    for statement in ('no public constructor', 'NO mechanized universal proof',
                      'not a theorem'):
        if statement.lower() not in (src+paper).lower():
            errors.append('missing trust-boundary statement '+statement)
    for case in ('sk.Var, sk.Sort, sk.Unit, sk.Star', 'sk.Pi, sk.Sigma',
                 'sk.Lam','sk.App','sk.Pair','sk.Fst, sk.Snd','sk.Id',
                 'sk.Refl','sk.J','sk.Let','sk.Ann'):
        if case not in law:errors.append('missing constructor traversal '+case)
    if '((e.motive, 2)' not in law and '(e.motive, 2)' not in law:
        errors.append('two-binder J premise missing')
    for pattern in ('def derive(', 'def replay(', 'def equation(',
                    'raise Exhausted(', 'raise LawError('):
        if pattern not in law:errors.append('missing witness boundary '+pattern)
    for token in ("'Π-β'", "'Σ-β₁'", "'Σ-β₂'", "'ζ'", "'J-β'",
                  'sk.synth(ctx, term)','sk.check(ctx, after, ty)',
                  'sk.convertible(term, after, len(ctx))'):
        if token not in reductions:errors.append('missing reduction contract '+token)
    for token in ('run_derivation_cycle23_native.sh',
                  'BLOCKED', 'exit 2', 'check_cycle24_metatheory.py'):
        if token not in run:errors.append('missing fail-closed native gate '+token)
    for file in (root/'Logic/Derivation').glob('*.mon'):
        nav=file.read_text().partition(';;; Navigation:')[2].partition(';;; Code:')[0]
        for line in nav.splitlines():
            if ' · ' in line or re.search(r'[├└│]─',line):
                if not line.startswith('  ') or line.startswith('   '):
                    errors.append('navigation indentation '+file.name)
    return errors


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--core', type=Path, default=Path(__file__).resolve().parents[1])
    args=p.parse_args()
    errors=inspect(args.core)
    for err in errors:print('FAIL:',err)
    if errors:return 1
    print('CYCLE24 SOURCE READY: finite metatheory reference, native proof authority UNVERIFIED')
    return 0

if __name__ == '__main__':raise SystemExit(main())
