#!/usr/bin/env python3
"""Cycle 40 source guard. This is NOT an actual Monad compiler/parser."""
from pathlib import Path
import re
from constructor_signature_contract import constructor_present

CORE = Path(__file__).resolve().parents[1]
DEPENDENT = CORE/'Logic/Derivation/DependentCore.mon'
LEVELS = CORE/'Logic/Derivation/LevelConstraints.mon'
DOC = CORE/'docs/Derivation-Universe-Conversion.org'
PROOF = CORE/'proofs/Cycle40/UniverseMax.agda'
REFERENCE = CORE/'tests/universe_constraints_reference.py'


def violations(source: str, dependent: str) -> list[str]:
    errors = []
    for name, typ in (('DCMeta', 'Nat → DCLevel'), ('DCParameter', 'String → DCLevel')):
        if not constructor_present(dependent, name, typ):
            errors.append('missing DCLevel constructor: '+name+' : '+typ)
    for token in (
        'data LevelPolynomial :: Set', 'data LevelConstraint :: Set',
        'data LevelDecision :: Set', 'normalize-rigid? : DCLevel',
        'normalize-rigid? (DCMeta _) = nil',
        'canonical-supremum', 'polynomial≤?',
        'zero-valuation lhs <= zero-valuation',
        'parameter-dominated? : LevelAtom →', 'rigid-level≡?',
        'data LevelExpansion :: Set',
        'expand-level : Nat → List Nat',
        'decide-with-assignments : Nat',
        '| nil = Unknown', '| False = Rejected',
    ):
        if token not in source: errors.append('missing universe invariant: '+token)
    for name, typ in (('Unassigned', 'Nat → LevelExpansion'),
                      ('Cyclic', 'Nat → LevelExpansion'),
                      ('Exhausted', 'LevelExpansion')):
        if not constructor_present(source, name, typ):
            errors.append('missing universe invariant: '+name+' : '+typ)
    if re.search(r'(?m)^(?:method|define)\s',source):
        errors.append('non-Agda top-level keyword introduced')
    if re.search(r'(?m)^\s*(?:Trust|Proof|Checked|Axiom)FromBool\s*:',source):
        errors.append('unchecked proof admission constructor')
    for match in re.finditer(r'(?m)^normalize-rigid\? \(DCMeta _\) = (.*)$',source):
        if match.group(1).strip() != 'nil':
            errors.append('unsolved universe meta was guessed')
    if re.search(r'\|\s*nil\s*=\s*Solved\b',source):
        errors.append('unknown universe promoted to solved')
    return errors


def preflight() -> list[str]:
    failures = []
    for path in (DEPENDENT, LEVELS, DOC, PROOF, REFERENCE):
        if not path.is_file(): failures.append('missing: '+str(path))
    if failures:return failures
    failures.extend(violations(LEVELS.read_text(), DEPENDENT.read_text()))
    contract = DOC.read_text()
    for token in ('Set ℓ', 'rigid', 'metavariable', 'WHY NECESSARY',
                  'WHY SUFFICIENT', 'independent', 'no arbitrary', 'agda'):
        if token.lower() not in contract.lower():
            failures.append('documentation missing: '+token)
    agda=PROOF.read_text()
    for token in ('--safe', 'lsuc-distributes-⊔', '⊔-commutative', '⊔-successor-absorption'):
        if token not in agda:failures.append('Agda submitted theorem missing: '+token)
    return failures


if __name__ == '__main__':
    issues=preflight()
    if issues:
        print('\n'.join('FAIL '+x for x in issues))
        raise SystemExit(1)
    print('PASS Cycle 40 universe normalization, meta separation, trust-boundary contracts')
    print('NOTE: reference-level conformance only; monadc and Agda still unverified')
