#!/usr/bin/env python3
"""Cycle 19 completeness / trust boundary source preflight (NOT kernel proof)."""
from __future__ import annotations
import argparse
from pathlib import Path
import re

SOURCES=(
    'Logic/Derivation/DependentCore.mon',
    'docs/Derivation-Dependent-Core.org',
    'tests/dependent_core_reference.py',
    'tests/universe_levels_reference.py',
    'tests/test_cycle19_dependent_core.py',
    'tests/test_cycle19_source_contract.py',
    'tests/derivation_cycle19_acceptance.mon',
    'tests/derivation_cycle19_reject_shape.mon',
    'tests/run_derivation_cycle19_native.sh',
)
CONSTRUCTORS=('DCZero','DCParameter','DCSuccessor','DCMaximum','DCLevelEqual',
 'DCVar','DCSort','DCPi','DCLambda','DCApply','DCSigma','DCPair',
 'DCFirst','DCSecond','DCUnit','DCStar','DCIdentity','DCReflexivity',
 'DCJ','DCLet','DCAnnotation')
KEYS=('Γ','⊢','𝒰','Π','Σ','λ','Id','J','≡','⊔','↦','─','⟨','⟩','𝟙','⋆')

def inspect(root:Path)->list[str]:
    bad=[]
    for path in SOURCES:
        if not (root/path).is_file():bad.append('MISSING '+path)
    if bad: return bad
    source=(root/SOURCES[0]).read_text(encoding='utf-8')
    paper=(root/SOURCES[1]).read_text(encoding='utf-8')
    native=(root/'tests/run_derivation_cycle19_native.sh').read_text(encoding='utf-8')
    code=source.split(';;; Code:',1)[-1]
    executable='\n'.join(line for line in code.splitlines() if not line.startswith('|'))
    if source.count(';;; Code:')!=1:bad.append('SOURCE missing exactly one code section')
    if not re.search(r'^module Logic\.Derivation\.DependentCore where\s*$',code,re.M):bad.append('MODULE identity')
    found=set(re.findall(r'^  = (DC\w+)\b',code,re.M))
    # Constructors in data blocks are algebraic alternatives, not methods.
    found |= set(re.findall(r'^  \| (DC\w+)\b',code,re.M))
    for name in CONSTRUCTORS:
        if name not in found: bad.append('CONSTRUCTOR missing '+name)
    if 'DCJ DCExpr DCExpr String String DCExpr DCExpr DCExpr DCExpr' not in code:
        bad.append('J must bind two names and four explicit expressions')
    if 'DCIdentity DCExpr DCExpr DCExpr' not in code:bad.append('IDENTITY type or endpoints missing')
    if 'DCPair DCExpr DCExpr DCExpr' not in code:bad.append('SIGMA annotated pair missing')
    if re.search(r'^(?:  \| |  = |  )(?:Admit|TrustMe|Certify|Unchecked|DCAdmit)\b',executable,re.M):
        bad.append('UNSOUND unchecked proof constructor')
    if re.search(r'^(?:  \| |  = |  )\w+\s*:\s*DCExpr\s*->\s*Proof\b',executable,re.M):
        bad.append('UNSOUND candidate-to-proof coercion')
    for glyph in KEYS:
        if glyph not in paper:bad.append('UNICODE missing '+glyph)
    for phrase in ('Γ,y:A,p:Id A a y','not a proof','fuel budget','Subject reduction',
                   'strong normalization','no equality reflection','No axiom K'):
        if phrase.casefold() not in paper.casefold():bad.append('PAPER obligation '+phrase)
    for marker in ('check_cycle19_dependent.py','test_cycle19_dependent_core.py',
                   'run_derivation_cycle18_native.sh','BLOCKED:','exit 2',
                   'derivation_cycle19_reject_shape.mon'):
        if marker not in native:bad.append('NATIVE missing '+marker)
    return bad

def main()->int:
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1])
    root=ap.parse_args().core
    problems=inspect(root)
    for p in problems:print('FAIL',p)
    if problems:return 1
    print('CYCLE 19 SOURCE-COMPLETE: dependent calculus paper + syntax + executable reference; native kernel NOT certified')
    return 0

if __name__=='__main__':raise SystemExit(main())
