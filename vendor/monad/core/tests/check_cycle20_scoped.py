#!/usr/bin/env python3
"""Cycle 20 source and trust-boundary gate; not formal proof of soundness."""
from __future__ import annotations
import argparse
from pathlib import Path
import re

REQUIRED = (
 'Logic/Derivation/ScopedKernel.mon',
 'docs/Derivation-Scoped-Kernel.org',
 'tests/scoped_kernel_reference.py',
 'tests/scoped_lowering_reference.py',
 'tests/test_cycle20_scoped_kernel.py',
 'tests/test_cycle20_named_lowering.py',
 'tests/test_cycle20_source_contract.py',
 'tests/derivation_cycle20_acceptance.mon',
 'tests/derivation_cycle20_reject_scope.mon',
 'tests/run_derivation_cycle20_native.sh',
)
CONSTRUCTORS=('SCVariable','SCSort','SCProduct','SCLambda','SCApplication',
 'SCSum','SCPair','SCFirst','SCSecond','SCUnit','SCStar','SCIdentity',
 'SCReflexivity','SCJ','SCLet','SCAnnotation','SCEmpty','SCBind')
GLYPHS=('Γ','Δ','⊢','Π','Σ','λ','𝒰','Id','≡','▷','⟦','⟧','↑','↓','↦','ρ','σ','ℓ','─')

def inspect(root:Path)->list[str]:
    failures=[]
    for name in REQUIRED:
        if not (root/name).is_file():failures.append('MISSING '+name)
    if failures:return failures
    src=(root/REQUIRED[0]).read_text(encoding='utf-8')
    paper=(root/REQUIRED[1]).read_text(encoding='utf-8')
    ref=(root/REQUIRED[2]).read_text(encoding='utf-8')
    native=(root/'tests/run_derivation_cycle20_native.sh').read_text(encoding='utf-8')
    lowering=(root/'tests/scoped_lowering_reference.py').read_text(encoding='utf-8')
    accept=(root/'tests/derivation_cycle20_acceptance.mon').read_text(encoding='utf-8')
    reject=(root/'tests/derivation_cycle20_reject_scope.mon').read_text(encoding='utf-8')
    if src.count(';;; Code:')!=1:failures.append('SOURCE missing unique code section')
    code=src.split(';;; Code:')[-1]
    active='\n'.join(l for l in code.splitlines() if not l.lstrip().startswith('|'))
    if not re.search(r'^module Logic\.Derivation\.ScopedKernel where\s*$',active,re.M):failures.append('MODULE identity')
    if 'import Data.Fin' not in code:failures.append('Fin dependency')
    if 'import Logic.Derivation.DependentCore' not in code:failures.append('dependent core prerequisite')
    if not re.search(r'^data SCExpr :: Nat -> Type\s*$',code,re.M):failures.append('SCExpr must be arity-indexed')
    if not re.search(r'^data SCTelescope :: Nat -> Type\s*$',code,re.M):failures.append('SCTelescope must be indexed')
    found=set(re.findall(r'^  (SC\w+)\s*:',code,re.M))
    for c in CONSTRUCTORS:
        if c not in found: failures.append('CONSTRUCTOR missing '+c)
    signatures={name:' '.join(value.split()) for name,value in
      re.findall(r'^  (SC\w+)\s*:\s*(.+?)(?=\n  SC\w+\s*:|\n\n|\Z)',code,re.M|re.S)}
    # Force *structural* binder counts, so no unscoped integer or omitted motive.
    if signatures.get('SCVariable')!='Fin n -> SCExpr n':failures.append('SCVariable must carry Fin n')
    if signatures.get('SCProduct')!='SCExpr n -> SCExpr (S n) -> SCExpr n':failures.append('Pi scope')
    if signatures.get('SCLambda')!='SCExpr n -> SCExpr (S n) -> SCExpr n':failures.append('lambda scope')
    if signatures.get('SCSum')!='SCExpr n -> SCExpr (S n) -> SCExpr n':failures.append('Sigma scope')
    if signatures.get('SCJ')!='SCExpr n -> SCExpr n -> SCExpr (S (S n)) -> SCExpr n -> SCExpr n -> SCExpr n -> SCExpr n':failures.append('J must bind y,p in motive only')
    if signatures.get('SCBind')!='SCTelescope n -> SCExpr n -> SCTelescope (S n)':failures.append('context prefix scope')
    if re.search(r'^  (?:SCAdmit|SCCertify|TrustMe|UnsafeCast|Postulate|Axiom)\s*:',active,re.M): failures.append('unchecked authority constructor')
    if re.search(r'\bSCExpr\s+\w+\s*->\s*Proof\b',active):failures.append('candidate-to-Proof coercion')
    for glyph in GLYPHS:
        if glyph not in paper:failures.append('UNICODE missing '+glyph)
    continuous_paper=' '.join(paper.split())
    for fragment in ('de Bruijn','NbE','subject reduction','strong normalization',
                     'no axiom K','neutral','quot','metatheory','J motive'):
        if fragment.lower() not in continuous_paper.lower():failures.append('PAPER obligation '+fragment)
    for needle in ('class Unknown','def instantiate(','def normal(','def synth(','def check(',
                   'class NVar','class NJ','remaining','raise Unknown','depth+2'):
        if needle not in ref:failures.append('REFERENCE missing '+needle)
    if 'SCVariable FZ' not in reject or 'SCExpr Z' not in reject:failures.append('REJECTION must test Fin Z')
    for needle in ('SCLambda','SCVariable FZ','SCProduct','SCIdentity'):
        if needle not in accept:failures.append('ACCEPTANCE missing '+needle)
    for marker in ('def lower(', 'def lower_context(', 'term.y,term.p'):
        if marker not in lowering:failures.append('LOWERING missing '+marker)
    for needle in ('check_cycle20_scoped.py','test_cycle20_scoped_kernel.py','test_cycle20_named_lowering.py',
                   'run_derivation_cycle19_native.sh','derivation_cycle20_reject_scope.mon',
                   'BLOCKED:', 'exit 2'):
        if needle not in native:failures.append('NATIVE gate missing '+needle)
    return failures

def main()->int:
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1])
    args=ap.parse_args()
    problems=inspect(args.core)
    for p in problems:print('FAIL',p)
    if problems:return 1
    print('CYCLE20 SOURCE READY: indexed candidate calculus, scoped NbE reference, native kernel not certified')
    return 0

if __name__=='__main__':raise SystemExit(main())
