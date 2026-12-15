"""Cycle 62 global-term protocol helpers (not a signature authority source).

The launcher controls bootstrap.json; clients can submit only typed declarations,
never populate the native global table or choose a trusted signature revision.
"""
from __future__ import annotations
from copy import deepcopy
import json

PROTOCOL='monad.agda.session.cycle61.v1'  # backward-compatible native session
BOOTSTRAP='monad.agda.session-bootstrap.cycle61.v1'

def node(tag, **attrs): return {'tag':tag,**attrs}
def var(index): return node('Var',index=index)
def sort(level=0): return node('Sort',level=level)
def glob(identity): return node('Global',origin=identity)
def app(fn, arg): return node('App',function=fn,argument=arg)
def pi(domain,codomain): return node('Pi',domain=domain,codomain=codomain)
def lam(domain,body): return node('Lam',domain=domain,body=body)
def eq(ty,left,right): return node('Id',ty=ty,left=left,right=right)
def refl(ty,value): return node('Refl',ty=ty,value=value)
UNIT=node('Unit'); STAR=node('Star')

def module(path,params=(),exports=()):
    return {'path':path,'parameters':list(params),'exports':list(exports)}

def bootstrap(*modules):
    return {'schema':BOOTSTRAP,'registry':list(modules)}

def declaration(owner, name, typ, body, transparency=None):
    d={'owner':owner,'origin':owner+'.'+name,'typ':deepcopy(typ),'body':deepcopy(body)}
    if transparency is not None:d['transparency']=transparency
    return d

def submit(revision,*definitions,hir=None):
    return {'schema':PROTOCOL,'op':'submit','expected_revision':revision,
            'hir':hir,'declarations':list(definitions)}

def inspect():return {'schema':PROTOCOL,'op':'inspect'}
def dependencies():return {'schema':PROTOCOL,'op':'dependencies'}
def canonical(obj):return json.dumps(obj,ensure_ascii=False,sort_keys=True,separators=(',',':'),allow_nan=False)
