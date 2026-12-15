#!/usr/bin/env python3
"""Normative Cycle 38 source specification check, NOT a Monad compiler test.

This checks the mathematical source spelling and authority boundary. It is
intentionally independent of native parser readiness and kernel acceptance.
"""
from pathlib import Path
import re

CORE = Path(__file__).resolve().parents[1]
THEORY = CORE / 'Logic' / 'Derivation'
SELECTED = sorted(THEORY.glob('*.mon')) + [CORE / 'prelude' / 'Data' / (n+'.mon') for n in (
    'Injection', 'Embedding', 'FiniteMap', 'DecidableSetoid', 'Fin', 'Vec')]


def inspect(core: Path = CORE):
    errors = []
    doc = core/'docs'/'Monad-Mathematical-Language-Contract.org'
    emb = core/'prelude'/'Data'/'Embedding.mon'
    inj = core/'prelude'/'Data'/'Injection.mon'
    sc = core/'Logic'/'Derivation'/'ScopedKernel.mon'
    cm = core/'Logic'/'Derivation'/'ContextMorphisms.mon'
    for path in (doc, emb, inj, sc, cm):
        if not path.is_file():errors.append('missing '+str(path.relative_to(core)))
    if errors:return errors
    d,e,i,s,c = (x.read_text('utf8') for x in (doc,emb,inj,sc,cm))
    for needle in ('* II. Definitions are equations', '* IV. First-class GADT languages',
                   '* VI. Compiler phases', 'GADT', 'trusted kernel', 'Unicode',
                   'name-resolution', 'independent', 'top-level', 'M1:', 'M5:'):
        if needle not in d:errors.append('normative contract missing '+needle)
    for needle in ('data Embedding 4 _↝_ :: Set → Set → Set',
                   'AsEmbedding : Injection a b → a ↝ b',
                   'apply-embedding : a ↝ b → a → b',
                   'compose-embedding (AsEmbedding first) (AsEmbedding second) =',
                   'identity-embedding = AsEmbedding IdentityInjection'):
        if needle not in e:errors.append('Embedding missing '+needle)
    if 'data Injection 4 _↣_ :: Set → Set → Set' not in i:
        errors.append('Injection has no mathematical nominal presentation')
    for op in ('Π','Σ','λ','Id','J','refl','𝒰'):
        if 'pattern '+op+' ' not in s:errors.append('missing language pattern '+op)
    for rule in ('language SCExpr','quotation     : ⟦_⟧','antiquotation : $_'):
        if rule not in s:errors.append('missing registered language capability '+rule)
    if not ('lift-renaming (lift-renaming rho)' in c and
            'lift-substitution (lift-substitution sigma)' in c):
        errors.append('two-binder J context operation not preserved')
    if re.search(r'(?m)^\s*(unsafeCast|admit|postulate|trustMe)\b', e+'\n'+i+'\n'+s):
        errors.append('unchecked proof authority slipped into source')
    for source in sorted((core/'Logic'/'Derivation').glob('*.mon')) + [
        core/'prelude'/'Data'/(n+'.mon') for n in ('Injection','Embedding','FiniteMap',
                                                'DecidableSetoid','Fin','Vec')]:
        if re.search(r'(?m)^(method|define)\s+[^\s]+\s+::', source.read_text('utf8')):
            errors.append('mandatory old-style declaration in '+str(source.relative_to(core)))
    return errors


if __name__ == '__main__':
    problems=inspect()
    for x in problems: print('FAIL',x)
    if problems:raise SystemExit(1)
    print('CYCLE 38 SPECIFICATION SURFACE READY — NOT NATIVE CERTIFICATION')
