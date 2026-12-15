#!/usr/bin/env python3
"""Source-only, fail-closed proof-theory preflight for Cycle 18.

This *cannot* certify native dependent types or prove consistency. It checks
file completeness, surface invariants and hard gates against accidental
introduction of unsafe or unrestricted proof constructors.
"""
from __future__ import annotations

import argparse
from pathlib import Path
import re

DOC = 'docs/Derivation-Foundations.org'
SRC = 'Logic/Derivation/NaturalDeduction.mon'
POS = 'tests/derivation_cycle18_acceptance.mon'
NEG = 'tests/derivation_cycle18_reject_postulate.mon'
RUN = 'tests/run_derivation_cycle18_native.sh'
PYTEST = 'tests/test_cycle18_natural_deduction.py'
REF = 'tests/nd_reference.py'

CONSTRUCTORS = (
    'Hypothesis', 'TopIntroduction', 'BottomElimination', 'AndIntroduction',
    'AndProjectionLeft', 'AndProjectionRight', 'OrIntroductionLeft',
    'OrIntroductionRight', 'OrElimination', 'ImpliesIntroduction',
    'ImpliesElimination',
)
FORMULAS = ('TopFormula','BottomFormula','AtomFormula','AndFormula',
            'OrFormula','ImpliesFormula')
REQUIRED_METHODS = ('rename-assumption', 'rename-proof', 'weaken-proof',
                    'evidence-at', 'rename-evidence', 'lift-evidence',
                    'identity-evidence', 'substitute-proof', 'cut-assumption')
GLYPHS = ('⊤','⊥','∧','∨','⇒','Γ','⊢','λ','Π','Σ','ℕ','≡','Id','𝒰','↪','▷')


def inspect(root: Path) -> list[str]:
    issues = []
    for item in (DOC,SRC,POS,NEG,RUN,PYTEST,REF):
        if not (root/item).is_file():
            issues.append('MISSING '+item)
    if issues:
        return issues
    doc=(root/DOC).read_text(encoding='utf-8')
    source=(root/SRC).read_text(encoding='utf-8')
    live=source.split(';;; Code:', 1)[-1]
    # Remove narrative lines and inline explanatory comments; check bodies.
    executable='\n'.join(line for line in live.splitlines()
                        if line.strip() and not line.lstrip().startswith('|'))
    for token in GLYPHS:
        if token not in doc:
            issues.append('UNICODE missing '+token)
    if not source.startswith(';;; NaturalDeduction.mon'):
        issues.append('HEADER not matching module')
    if 'module Logic.Derivation.NaturalDeduction where' not in executable:
        issues.append('MODULE not matching file path')
    expected=set(CONSTRUCTORS)
    found=set(re.findall(r'^\s{2}([A-Z]\w*)\s*:', executable, re.M))
    absent=expected-found
    if absent:
        issues.append('CONSTRUCTORS missing '+','.join(sorted(absent)))
    for con in FORMULAS:
        if con not in found:
            issues.append('FORMULA missing '+con)
    # The source must NOT grant proof authority via primitive Cut or a
    # generic constructor from String/Bool to NDProof.
    if re.search(r'^\s{2}(?:Cut|Admit|Postulate|TrustMe|Axiom)\s*:', executable, re.M):
        issues.append('AXIOM added unsafe proof constructor')
    if re.search(r'^\s{2}\w+\s*:\s*(?:String|Bool)\s*->\s*NDProof', executable, re.M):
        issues.append('AXIOM unsafe Bool/String certificate')
    for method in REQUIRED_METHODS:
        if not re.search(r'^method\s+'+re.escape(method)+r'\s*::',executable,re.M):
            issues.append('MISSING method '+method)
    for marker in ('(KeepAssumption emb) left', '(KeepAssumption emb) right',
                   '(lift-evidence env) left', '(lift-evidence env) right'):
        if marker not in executable:
            issues.append('BINDER propagation missing '+marker)
    if re.search(r'\b(?:unsafe-cast|trust-me|axiom)\b', executable):
        issues.append('UNSAFE in executable source')
    native=(root/RUN).read_text(encoding='utf-8')
    for marker in ('check_cycle18_foundations.py','test_cycle18_natural_deduction.py',
                   'run_derivation_cycle14_native.sh',
                   'core/Logic/Derivation/NaturalDeduction.mon',
                   'derivation_cycle18_acceptance.mon',
                   'derivation_cycle18_reject_postulate.mon',
                   'exit 2','"$MONAD_BIN" check'):
        if marker not in native:
            issues.append('NATIVE missing '+marker)
    old=(root/'tests/run_derivation_cycle14_native.sh').read_text(encoding='utf-8')
    if 'core/Logic/Derivation/NaturalDeduction.mon' not in old:
        issues.append('NATIVE old gate not updated for source integrity')
    if 'real' not in doc.lower() and 'native' not in doc.lower():
        issues.append('DOC lacks trust boundary')
    return issues


def main() -> int:
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1])
    core=parser.parse_args().core
    findings=inspect(core)
    for finding in findings:
        print('FAIL [CYCLE18-SOURCE]',finding)
    if findings:
        return 1
    print('CYCLE18-SOURCE: OK (Unicode theory, indexed rules, cut and native gate); NO native proof checking performed')
    return 0


if __name__=='__main__':
    raise SystemExit(main())
