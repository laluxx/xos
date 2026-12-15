#!/usr/bin/env python3
"""Cycle 33: method ownership and structurally injective GADT surface.

Lexical consistency check only. This does NOT typecheck Monad's GADTs.
"""
from pathlib import Path
import re
import argparse

OWNED = {
    'prelude/Data/Injection.mon': 'Injection',
    'prelude/Data/Embedding.mon': 'Embedding',
    'prelude/Data/FiniteMap.mon': 'FiniteMap',
    'prelude/Data/DecidableSetoid.mon': 'DecidableSetoid',
}
REQUIRED = tuple(OWNED) + ('docs/Derivation-Module-Ownership.org',)

def inspect(core: Path) -> list[str]:
    errors = [f'missing {p}' for p in REQUIRED if not (core/p).is_file()]
    if errors: return errors
    sources = {name:(core/name).read_text('utf-8') for name in OWNED}
    for name, owner in OWNED.items():
        source = sources[name]
        if not re.search(r'(?m)^module Data\.'+owner+r'\b',source):
            errors.append(f'{owner}: module declaration missing')
        if not re.search(r'(?m)^data '+owner+r' ::',source):
            errors.append(f'{owner}: no module-owned GADT/data type')
        if not re.search(r'(?m)^method \S+ ::',source):
            errors.append(f'{owner}: expected method API missing')
        if re.search(r'(?m)^\s*(postulate|axiom|unsafeCast|admit)\b',source):
            errors.append(f'{owner}: unchecked proof authority')
        nav=source.partition(';;; Navigation:')[2].partition(';;; Code:')[0]
        for line in nav.splitlines():
            if ' · ' in line or '─' in line:
                if not line.startswith('  ') or line.startswith('   '):
                    errors.append(f'{owner}: bad tree indentation')
    injection = sources['prelude/Data/Injection.mon']
    try:
        constructors = injection.split('data Injection ::',1)[1].split('\n\n',1)[0]
    except IndexError:
        constructors = ''
    for signature in (
        'IdentityInjection : Injection a a',
        'WeakenFinInjection : Injection (Fin n) (Fin (S n))',
        'ShiftFinInjection : Injection (Fin n) (Fin (S n))',
        'SkipFinInjection : Fin (S n) -> Injection (Fin n) (Fin (S n))',
        'ComposeInjection : Injection a b -> Injection b c -> Injection a c',
    ):
        if signature not in constructors: errors.append(f'missing structural constructor: {signature}')
    if '-> Bool' in constructors or '-> (a -> b)' in constructors or '(a -> b) -> Injection' in constructors:
        errors.append('injection constructor accepts unchecked mapping or Bool witness')
    for case in ('IdentityInjection x -> x', 'WeakenFinInjection x -> fin-weaken x',
                 'ShiftFinInjection x -> FS x', '(SkipFinInjection hole) x -> insert-index hole x',
                 'apply-injection second (apply-injection first x)'):
        if case not in injection: errors.append('injection interpreter missing branch: '+case)
    em=sources['prelude/Data/Embedding.mon']
    for marker in ('AsEmbedding : Injection a b -> Embedding a b',
                   'apply-injection injection x', 'AsEmbedding (ComposeInjection first second)'):
        if marker not in em: errors.append('Embedding does not reuse injection: '+marker)
    fm=sources['prelude/Data/FiniteMap.mon']
    for marker in ('FiniteMapValue : (Fin n -> Fin m) -> FiniteMap n m',
                   '(FiniteMapValue f) x -> f x'):
        if marker not in fm: errors.append('missing generic finite map: '+marker)
    st=sources['prelude/Data/DecidableSetoid.mon']
    for marker in ('DiscreteFinSetoid : DecidableSetoid n',
                   'UniversalFinSetoid : DecidableSetoid n',
                   'DiscreteFinSetoid x y -> eq? x y',
                   'UniversalFinSetoid _ _ -> True'):
        if marker not in st: errors.append('missing lawful finite setoid: '+marker)
    if 'data DecidableSetoid ::' in st and re.search(r'(?m)^\s*\w+ : \(Fin n -> Fin n -> Bool\) -> DecidableSetoid n',st):
        errors.append('raw decidable relation promoted to a proven setoid')
    if 'import Data.Embedding' in injection or 'import Data.Injection' in fm:
        errors.append('cyclic mapping abstraction dependency')
    return errors

if __name__ == '__main__':
    ap=argparse.ArgumentParser();ap.add_argument('--core',type=Path,default=Path(__file__).resolve().parents[1])
    issues=inspect(ap.parse_args().core)
    for issue in issues:print('FAIL:',issue)
    if issues:raise SystemExit(1)
    print('CYCLE33 SOURCE READY — GADT NATIVE COMPILATION NOT VERIFIED')
