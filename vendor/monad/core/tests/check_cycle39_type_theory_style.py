#!/usr/bin/env python3
"""Cycle 39 native-source *contract*, not a compiler or proof-kernel test.

All modules in the mathematical derivation family follow the SAME surface:
predicative Set, keyword-free equational groups, Unicode signatures, indexed
GADT constructors, and an unbroken proof-authority boundary.
"""
from pathlib import Path
import re
from constructor_signature_contract import constructor_present

CORE = Path(__file__).resolve().parents[1]
TYPE_THEORY = sorted((CORE / 'Logic/Derivation').glob('*.mon')) + [CORE / 'Logic/Derivation.mon']
SUPPORT = [CORE / 'prelude/Data' / f'{x}.mon' for x in
           ('Fin', 'Vec', 'Injection', 'Embedding', 'FiniteMap', 'DecidableSetoid')]


def code_only(src: str) -> str:
    return '\n'.join(line for line in src.splitlines()
                     if not line.lstrip().startswith(('|', ';;;', ';;')))


def violations(path: Path, src: str) -> list[str]:
    code = code_only(src)
    errors = []
    if re.search(r'(?m)^(?:method|define)\b', code):
        errors.append('compulsory top-level method/define')
    if re.search(r'(?m)^data\s+\w+\s*$',code) and path in TYPE_THEORY:
        errors.append('data has no explicitly stated Set kind')
    if re.search(r'(?m)^data\s+.*(?:\bType\b)', code):
        errors.append('ambient Type in GADT kind')
    if re.search(r'(?m)^\s*\w[\w\-?!]*\s*:\s*.*?\bType\b',code):
        errors.append('ambient Type in signature')
    # Test drawers are DSL input, never continuations of the last definition.
    if '\ntests\n' in src:
        tail = src.split('\ntests\n', 1)[1]
        if any(line and not line.startswith((' ', '|', ';')) for line in tail.splitlines()):
            errors.append('test drawer escaped its lexical indentation')
    if re.search(r'(?m)^\s*(?:UnsafeAdmit|TrustFromBool|ProofFromBool|AxiomFromBool)\s*:',code):
        errors.append('unchecked proof constructor')
    return errors


def preflight() -> list[str]:
    errors = []
    for path in TYPE_THEORY + SUPPORT:
        if not path.is_file():
            errors.append(f'missing: {path}'); continue
        errors += [f'{path.relative_to(CORE)}: {x}' for x in violations(path,path.read_text())]
    required = {
      'Logic/Derivation/ScopedKernel.mon': ['SCExpr','SCJ','S (S n)','pattern Π','pattern Σ','pattern λ'],
      'Logic/Derivation/ContextMorphisms.mon': ['rename-expression', 'substitute-expression', 'lift-substitution'],
      'Logic/Derivation/Equivalence.mon': ['data Equivalence','data Respectful','MkEquivalence',
          'reflexive', 'symmetric', 'transitive', 'preserve-respectfulness',
          'compose-respectful', 'Set (ℓₐ ⊔ ℓᵦ ⊔ ℓᵣ ⊔ ℓₛ)'],
      'prelude/Data/Embedding.mon': ['data Embedding 4 _↝_ :: Set → Set → Set'],
      'Logic/Derivation/DependentCore.mon': ['data DCLevel :: Set','data DCExpr :: Set'],
      'Logic/Derivation.mon': ['data Derivation :: Set','check-derivation :','search-check :'],
    }
    for rel, tokens in required.items():
        text=(CORE/rel).read_text()
        for token in tokens:
            if token not in text:errors.append(f'{rel}: missing {token}')
    if not constructor_present((CORE/'Logic/Derivation/DependentCore.mon').read_text(), 'DCJ'):
        errors.append('DependentCore: missing DCJ constructor')
    doc=CORE/'docs/Monad-Type-Theory-Source-Standard.org'
    if not doc.is_file():errors.append('missing normative Set source standard')
    return errors


if __name__ == '__main__':
    issues=preflight()
    if issues:
        print('\n'.join('FAIL: '+x for x in issues));raise SystemExit(1)
    print(f'PASS: {len(TYPE_THEORY)} mathematical modules + {len(SUPPORT)} indexed support modules; '
          'Agda-style Set universes, keyword-free equations, GADT invariants')
    print('NOTE: source-only; no native monadc typecheck or Agda proof admission')
