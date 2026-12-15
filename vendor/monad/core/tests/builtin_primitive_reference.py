"""Independent finite ground-equation model; NEVER a trusted theorem kernel."""
from dataclasses import dataclass

@dataclass(frozen=True)
class Refl:
    value: object

@dataclass(frozen=True)
class Pair:
    fst: object
    snd: object

def j(base, *, source, target, proof):
    if not isinstance(proof,Refl) or proof.value!=source or target!=source:
        raise ValueError('J may reduce only on a checked reflexivity proof')
    return base

def add(n,m):
    if min(n,m)<0: raise ValueError('negative Nat')
    return m if n==0 else 1+add(n-1,m)

def minus(n,m):
    if min(n,m)<0: raise ValueError('negative Nat')
    return n if m==0 else 0 if n==0 else minus(n-1,m-1)

def multiply(n,m):
    if min(n,m)<0: raise ValueError('negative Nat')
    return 0 if n==0 else add(m,multiply(n-1,m))

def join(*levels):
    if any(x<0 for x in levels): raise ValueError('negative Level')
    return max(levels) if levels else 0

def listfold(f,z,xs):
    return z if not xs else f(xs[0],listfold(f,z,xs[1:]))

def maybe_bind(x,f):
    return None if x is None else f(x)
