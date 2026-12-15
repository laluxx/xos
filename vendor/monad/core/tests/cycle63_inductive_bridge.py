"""Cycle 63 bounded first-order inductive schema and total fold wire builders.

Pure serialization helpers only: the C++ session performs ALL checking.
"""
from __future__ import annotations
from copy import deepcopy
import cycle62_global_bridge as base

PROTOCOL = base.PROTOCOL

def constant(typ): return {"kind":"constant", "typ":deepcopy(typ)}
def recursive(): return {"kind":"recursive"}
def constructor(origin, *fields): return {"origin":origin,"fields":list(fields)}
def family(owner, name, *constructors, level=0):
    return {"owner":owner,"origin":f"{owner}.{name}","level":level,
            "constructors":list(constructors)}
def admit(revision, *families):
    return {"schema":PROTOCOL,"op":"submit_inductive", "expected_revision":revision,
            "families":list(families)}
def inspect(): return {"schema":PROTOCOL,"op":"inductives"}
def fold(family, result, scrutinee, *arms):
    return {"tag":"Fold","family":family,"result":deepcopy(result),
            "scrutinee":deepcopy(scrutinee),
            "branches":[{"origin":origin,"algebra":deepcopy(body)} for origin,body in arms]}

def nat(owner='M',name='ℕ'):
    n=f'{owner}.{name}'
    return family(owner,name,constructor(f'{owner}.zero'),
                  constructor(f'{owner}.suc',recursive()))

def numeral(n,owner='M'):
    t=base.glob(f'{owner}.zero')
    for _ in range(n):t=base.app(base.glob(f'{owner}.suc'),t)
    return t
