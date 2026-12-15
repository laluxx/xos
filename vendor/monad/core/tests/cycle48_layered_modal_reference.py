"""Executable, independently checked reference for a total two-layer CMTT fragment.

This is NOT the Monad compiler or a theorem kernel. It rejects ill-typed
source, retains explicit open contexts, and makes quotation non-evaluating.
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Callable, Union

class ModalError(ValueError): pass

@dataclass(frozen=True)
class Nat: pass

@dataclass(frozen=True)
class Unit: pass

@dataclass(frozen=True)
class Arr:
    domain: Ty
    codomain: Ty

Ty = Union[Nat, Unit, Arr]
NAT, UNIT = Nat(), Unit()
Ctx = tuple[Ty, ...]  # oldest to newest; 0 means newest variable

@dataclass(frozen=True)
class Var:
    index: int
@dataclass(frozen=True)
class Lit:
    value: int
@dataclass(frozen=True)
class Star: pass
@dataclass(frozen=True)
class Plus:
    left: Term
    right: Term
@dataclass(frozen=True)
class Lam:
    domain: Ty
    body: Term
@dataclass(frozen=True)
class App:
    fn: Term
    arg: Term
Term = Union[Var, Lit, Star, Plus, Lam, App]

def _ty(t: object) -> bool:
    return type(t) in (Nat, Unit) or (type(t) is Arr and _ty(t.domain) and _ty(t.codomain))

def _ctx(ctx: Ctx) -> None:
    if type(ctx) is not tuple or any(not _ty(t) for t in ctx):
        raise ModalError('invalid typed context')

def infer(ctx: Ctx, term: Term) -> Ty:
    _ctx(ctx)
    if type(term) is Var:
        i = term.index
        if type(i) is not int or i < 0 or i >= len(ctx):
            raise ModalError('escaped or noncanonical de Bruijn variable')
        return ctx[-1-i]
    if type(term) is Lit:
        if type(term.value) is not int or term.value < 0:
            raise ModalError('object natural must be nonnegative')
        return NAT
    if type(term) is Star: return UNIT
    if type(term) is Plus:
        if infer(ctx, term.left) != NAT or infer(ctx, term.right) != NAT:
            raise ModalError('addition expects natural operands')
        return NAT
    if type(term) is Lam:
        if not _ty(term.domain): raise ModalError('invalid lambda domain')
        return Arr(term.domain, infer(ctx+(term.domain,),term.body))
    if type(term) is App:
        fty = infer(ctx,term.fn)
        aty = infer(ctx,term.arg)
        if type(fty) is not Arr or fty.domain != aty:
            raise ModalError('application type mismatch')
        return fty.codomain
    raise ModalError('unknown or forged object constructor')

def _check_value(ty: Ty, v: object) -> None:
    if ty == NAT:
        if type(v) is not int or v < 0: raise ModalError('expected Nat')
    elif ty == UNIT:
        if v is not None: raise ModalError('expected unit')
    elif type(ty) is Arr:
        if not callable(v): raise ModalError('expected function')
    else: raise ModalError('invalid type')

def check_env(ctx: Ctx, env: tuple) -> None:
    _ctx(ctx)
    if type(env) is not tuple or len(env) != len(ctx):
        raise ModalError('context/environment length mismatch')
    for t,v in zip(ctx,env): _check_value(t,v)

def _eval(ctx: Ctx, term: Term, env: tuple):
    if type(term) is Var: return env[-1-term.index]
    if type(term) is Lit: return term.value
    if type(term) is Star: return None
    if type(term) is Plus: return _eval(ctx,term.left,env)+_eval(ctx,term.right,env)
    if type(term) is Lam:
        def fn(x):
            _check_value(term.domain,x)
            result = _eval(ctx+(term.domain,),term.body,env+(x,))
            _check_value(infer(ctx+(term.domain,), term.body),result)
            return result
        return fn
    if type(term) is App:
        return _eval(ctx,term.fn,env)(_eval(ctx,term.arg,env))
    raise ModalError('not a typed term')

@dataclass(frozen=True)
class Box:
    ctx: Ctx
    typ: Ty
    term: Term

def quote(ctx: Ctx, term: Term) -> Box:
    return Box(ctx,infer(ctx,term),term)

def _valid_box(box: Box) -> None:
    if type(box) is not Box or infer(box.ctx,box.term) != box.typ:
        raise ModalError('forged or stale contextual type')

def eval_code(box: Box, env: tuple):
    _valid_box(box)
    check_env(box.ctx,env)
    value = _eval(box.ctx,box.term,env)
    _check_value(box.typ,value)
    return value

def eval_closed(box: Box):
    _valid_box(box)
    if box.ctx: raise ModalError('closed eval requires empty context')
    return eval_code(box,())

def head(box: Box) -> str:
    _valid_box(box)
    return {Var:'var',Lit:'nat',Star:'unit',Plus:'add',Lam:'lam',App:'app'}[type(box.term)]

@dataclass(frozen=True)
class Renaming:
    target: Ctx
    source: Ctx
    indices: tuple[int,...]  # source de Bruijn index -> target index

    def __post_init__(self):
        _ctx(self.target);_ctx(self.source)
        if type(self.indices) is not tuple or len(self.indices)!=len(self.source):
            raise ModalError('renaming arity')
        for j,i in enumerate(self.indices):
            if type(i) is not int or not (0<=i<len(self.target)) or self.source[-1-j]!=self.target[-1-i]:
                raise ModalError('renaming escapes or changes type')

def rename(term: Term, ren: Renaming) -> Term:
    if infer(ren.source,term) is None: raise ModalError('impossible')
    def go(t,r):
        if type(t) is Var: return Var(r.indices[t.index])
        if type(t) is Lit or type(t) is Star: return t
        if type(t) is Plus: return Plus(go(t.left,r),go(t.right,r))
        if type(t) is Lam:
            rr=Renaming(r.target+(t.domain,),r.source+(t.domain,),(0,)+tuple(x+1 for x in r.indices))
            return Lam(t.domain,go(t.body,rr))
        if type(t) is App: return App(go(t.fn,r),go(t.arg,r))
        raise ModalError('invalid syntax')
    result=go(term,ren)
    assert infer(ren.target,result)==infer(ren.source,term)
    return result

@dataclass(frozen=True)
class Sub:
    target: Ctx
    source: Ctx
    terms: tuple[Term,...]  # oldest to newest
    def __post_init__(self):
        _ctx(self.source);_ctx(self.target)
        if type(self.terms) is not tuple or len(self.terms)!=len(self.source):
            raise ModalError('substitution arity')
        for typ,term in zip(self.source,self.terms):
            if infer(self.target,term)!=typ:
                raise ModalError('substitution type mismatch')

def lift(sub: Sub,typ: Ty) -> Sub:
    ren=Renaming(sub.target+(typ,),sub.target,tuple(i+1 for i in range(len(sub.target))))
    return Sub(sub.target+(typ,),sub.source+(typ,),tuple(rename(t,ren) for t in sub.terms)+(Var(0),))

def substitute(term: Term, sub: Sub) -> Term:
    typ=infer(sub.source,term)
    def go(t,s):
        if type(t) is Var: return s.terms[-1-t.index]
        if type(t) is Lit or type(t) is Star: return t
        if type(t) is Plus: return Plus(go(t.left,s),go(t.right,s))
        if type(t) is Lam: return Lam(t.domain,go(t.body,lift(s,t.domain)))
        if type(t) is App: return App(go(t.fn,s),go(t.arg,s))
        raise ModalError('invalid substitution node')
    result=go(term,sub)
    assert infer(sub.target,result)==typ
    return result

def splice(box: Box, sub: Sub) -> Box:
    _valid_box(box)
    if box.ctx!=sub.source: raise ModalError('source telescope mismatch')
    return quote(sub.target,substitute(box.term,sub))

def interpret_sub(sub: Sub,env:tuple)->tuple:
    check_env(sub.target,env)
    return tuple(eval_code(quote(sub.target,t),env) for t in sub.terms)

# Layer-1 terms are separate from layer-0 syntax. There is deliberately no TC.
@dataclass(frozen=True)
class MetaCode:
    ctx: Ctx
    typ: Ty
@dataclass(frozen=True)
class MetaValue:
    typ: Ty
@dataclass(frozen=True)
class MetaHead: pass
MetaTy = Union[MetaCode,MetaValue,MetaHead]
@dataclass(frozen=True)
class MQuote:
    ctx: Ctx
    term: Term
@dataclass(frozen=True)
class MSplice:
    code: MetaTerm
    sub: Sub
@dataclass(frozen=True)
class MInspect:
    code: MetaTerm
@dataclass(frozen=True)
class MRun:
    code: MetaTerm
    env: tuple
MetaTerm = Union[MQuote,MSplice,MInspect,MRun]

def infer_meta(t: MetaTerm) -> MetaTy:
    if type(t) is MQuote: return MetaCode(t.ctx,infer(t.ctx,t.term))
    if type(t) is MSplice:
        ty=infer_meta(t.code)
        if type(ty) is not MetaCode or ty.ctx!=t.sub.source:
            raise ModalError('ill-typed modal splice')
        return MetaCode(t.sub.target,ty.typ)
    if type(t) is MInspect:
        if type(infer_meta(t.code)) is not MetaCode: raise ModalError('inspect requires code')
        return MetaHead()
    if type(t) is MRun:
        ty=infer_meta(t.code)
        if type(ty) is not MetaCode: raise ModalError('eval requires boxed code')
        check_env(ty.ctx,t.env)
        return MetaValue(ty.typ)
    raise ModalError('unknown or forged layer-1 constructor')

def eval_meta(t: MetaTerm):
    infer_meta(t)
    if type(t) is MQuote: return quote(t.ctx,t.term)
    if type(t) is MSplice: return splice(eval_meta(t.code),t.sub)
    if type(t) is MInspect: return head(eval_meta(t.code))
    if type(t) is MRun: return eval_code(eval_meta(t.code),t.env)
    raise ModalError('bad meta term')
