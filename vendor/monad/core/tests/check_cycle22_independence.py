#!/usr/bin/env python3
"""Cycle 22 static research gate: two separately implemented checkers, no seals."""
from __future__ import annotations
import argparse
import ast
from pathlib import Path
import re

FILES = (
    'Logic/Derivation/IndependentKernel.mon',
    'docs/Derivation-Independent-Kernel.org',
    'tests/independent_kernel_reference.py',
    'tests/dual_kernel_reference.py',
    'tests/review_kernel_artifact_dual.py',
    'tests/test_cycle22_independent_kernel.py',
    'tests/test_cycle22_source_contract.py',
    'tests/run_derivation_cycle22_native.sh',
    'tests/kernel_artifact_reference.py',
    'tests/scoped_kernel_reference.py',
)

FORBIDDEN_IMPORTS = (
    'scoped_kernel_reference', 'kernel_artifact_reference',
    'dual_kernel_reference', 'dependent_core_reference',
    'scoped_lowering_reference', 'independent_kernel_reference',
)
REQUIRED_GLYPHS = ('Γ','⊢','𝒰','Π','Σ','λ','Id','≡','↑','ρ','β','ζ','↦','↛','⋆','π','▷','⊥')

def inspect(core: Path) -> list[str]:
    errors=[]
    for p in FILES:
        if not (core/p).is_file(): errors.append('missing '+p)
    if errors:return errors
    src=(core/FILES[0]).read_text(encoding='utf-8')
    paper=(core/FILES[1]).read_text(encoding='utf-8')
    ref=(core/FILES[2]).read_text(encoding='utf-8')
    dual=(core/FILES[3]).read_text(encoding='utf-8')
    cli=(core/FILES[4]).read_text(encoding='utf-8')
    native=(core/FILES[7]).read_text(encoding='utf-8')
    code=src.split(';;; Code:')
    if len(code)!=2:errors.append('unique Monad code section')
    if not re.search(r'^module Logic\.Derivation\.IndependentKernel where\s*$',src,re.M):
        errors.append('independent module identity')
    for name in ('ICClosedCandidate','ICAgreedReference','ICRejected','ICDisagreement','ICUnknown'):
        if not re.search(r'^\s*'+name+r'\s*:',src,re.M):errors.append('missing data '+name)
    active='\n'.join(l for l in code[-1].splitlines() if not l.lstrip().startswith('|'))
    if re.search(r'^\s*(?:ICAdmit|ICCertified|ICTrust|ICSeal|Admit)\s*:',active,re.M):
        errors.append('unchecked theorem-admission constructor')
    try:
        tree=ast.parse(ref)
    except SyntaxError:
        errors.append('invalid independent model source')
        return errors
    imported=[]
    for node in ast.walk(tree):
        if isinstance(node,ast.Import):imported.extend(a.name for a in node.names)
        if isinstance(node,ast.ImportFrom):imported.append(node.module or '')
        if isinstance(node,ast.Call) and isinstance(node.func,ast.Name) and node.func.id in ('eval','exec','compile'):
            errors.append('dynamic code execution in independent checker')
    for item in FORBIDDEN_IMPORTS:
        if any(name == item or name.startswith(item+'.') for name in imported):
            errors.append('second checker imports first or harness: '+item)
    for function in ('decode','_parse_expr','lift','plug','head','normal','equal',
                     'infer','verify_context','verify','review'):
        if not re.search(r'^def '+function+r'\(',ref,re.M):errors.append('independent algorithm missing '+function)
    for marker in ("PROFILE = 'monad.closed-judgment/1'", "status: str", 'Indeterminate',
                   "return Review('UNKNOWN'", "return Review('REFERENCE_CHECKED'",
                   "return Review('REJECTED'", 'hashlib.sha256', 'object_pairs_hook=_object'):
        if marker not in ref:errors.append('wire/trust missing '+marker)
    for marker in ("'DISAGREEMENT'", "'UNKNOWN'", "'AGREED_REFERENCE_CHECKED'",
                   'first.review(blob)', 'second.review(blob', 'digest'):
        if marker not in dual:errors.append('comparison missing '+marker)
    if 'AGREED_REFERENCE_CHECKED' not in cli or "status == 'UNKNOWN'" not in cli:
        errors.append('CLI must not certify')
    for glyph in REQUIRED_GLYPHS:
        if glyph not in paper: errors.append('mathematical Unicode missing '+glyph)
    for marker in ('Strong normalization','substitution','independent',
                   'soundness','conversion','weakening','Lean 4','Agda',
                   'metatheory','future verifier','J','normalization by evaluation'):
        if marker.lower() not in paper.lower():errors.append('paper missing '+marker)
    for marker in ('check_cycle22_independence.py','test_cycle22_independent_kernel.py',
                   'test_cycle22_source_contract.py','run_derivation_cycle21_native.sh',
                   'BLOCKED','exit 2'):
        if marker not in native:errors.append('native fail-closed gate missing '+marker)
    return errors

if __name__ == '__main__':
    ap=argparse.ArgumentParser()
    ap.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1])
    root=ap.parse_args().core
    problems=inspect(root)
    for p in problems:print('FAIL:',p)
    if not problems:print('CYCLE22 READY: independent Python checker + fail-closed comparison; native kernel not certified')
    raise SystemExit(bool(problems))
