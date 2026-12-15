"""Cycle 19: small executable REFERENCE checker for predicative λΠΣ𝑈Id.

This is not the Monad compiler, not a certified kernel, and not a termination
proof. Rules are deliberately syntax-directed. Contexts are ordered; binders
must be fresh in their typing contexts. Capture-avoiding substitution is fully
implemented for the named representation. Reduction has a hard step budget
and exhaustion is Unknown, NEVER proof of non-convertibility.
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Union

class KernelError(Exception): pass
class Unknown(KernelError): pass

@dataclass(frozen=True)
class Var: name: str
@dataclass(frozen=True)
class Sort: level: int
@dataclass(frozen=True)
class Pi:
    var: str
    domain: 'Expr'
    codomain: 'Expr'
@dataclass(frozen=True)
class Lam:
    var: str
    domain: 'Expr'
    body: 'Expr'
@dataclass(frozen=True)
class App:
    function: 'Expr'
    argument: 'Expr'
@dataclass(frozen=True)
class Sigma:
    var: str
    domain: 'Expr'
    codomain: 'Expr'
@dataclass(frozen=True)
class Pair:
    first: 'Expr'
    second: 'Expr'
    sigma: 'Expr'
@dataclass(frozen=True)
class Fst: pair: 'Expr'
@dataclass(frozen=True)
class Snd: pair: 'Expr'
@dataclass(frozen=True)
class Unit: pass
@dataclass(frozen=True)
class Star: pass
@dataclass(frozen=True)
class Id:
    ty: 'Expr'
    left: 'Expr'
    right: 'Expr'
@dataclass(frozen=True)
class Refl:
    ty: 'Expr'
    value: 'Expr'
@dataclass(frozen=True)
class J:
    ty: 'Expr'
    anchor: 'Expr'
    y: str
    p: str
    motive: 'Expr'
    base: 'Expr'
    target: 'Expr'
    path: 'Expr'
@dataclass(frozen=True)
class Let:
    var: str
    ty: 'Expr'
    value: 'Expr'
    body: 'Expr'
@dataclass(frozen=True)
class Ann:
    term: 'Expr'
    ty: 'Expr'

Expr = Union[Var,Sort,Pi,Lam,App,Sigma,Pair,Fst,Snd,Unit,Star,Id,Refl,J,Let,Ann]
Context = tuple[tuple[str,Expr], ...]


def free(e: Expr) -> frozenset[str]:
    if isinstance(e,Var): return frozenset((e.name,))
    if isinstance(e,(Sort,Unit,Star)): return frozenset()
    if isinstance(e,(Pi,Lam,Sigma,Let)):
        if isinstance(e,Let): return free(e.ty)|free(e.value)|(free(e.body)-{e.var})
        return free(e.domain)|(free(e.codomain if not isinstance(e,Lam) else e.body)-{e.var})
    if isinstance(e,J):
        return (free(e.ty)|free(e.anchor)|free(e.base)|free(e.target)|free(e.path)|
                (free(e.motive)-{e.y,e.p}))
    fields=(e.function,e.argument) if isinstance(e,App) else (
        (e.first,e.second,e.sigma) if isinstance(e,Pair) else
        (e.pair,) if isinstance(e,(Fst,Snd)) else
        (e.ty,e.left,e.right) if isinstance(e,Id) else
        (e.ty,e.value) if isinstance(e,Refl) else
        (e.term,e.ty) if isinstance(e,Ann) else None)
    if fields is None: raise TypeError(type(e))
    return frozenset().union(*(free(x) for x in fields))


def all_names(e:Expr) -> frozenset[str]:
    if isinstance(e,Var): return frozenset((e.name,))
    if isinstance(e,(Sort,Unit,Star)): return frozenset()
    if isinstance(e,(Pi,Lam,Sigma)):
        return all_names(e.domain)|all_names(e.codomain if not isinstance(e,Lam) else e.body)|{e.var}
    if isinstance(e,Let): return all_names(e.ty)|all_names(e.value)|all_names(e.body)|{e.var}
    if isinstance(e,J):
        return (all_names(e.ty)|all_names(e.anchor)|all_names(e.motive)|all_names(e.base)|
                all_names(e.target)|all_names(e.path)|{e.y,e.p})
    if isinstance(e,App): fields=(e.function,e.argument)
    elif isinstance(e,Pair): fields=(e.first,e.second,e.sigma)
    elif isinstance(e,(Fst,Snd)): fields=(e.pair,)
    elif isinstance(e,Id): fields=(e.ty,e.left,e.right)
    elif isinstance(e,Refl): fields=(e.ty,e.value)
    elif isinstance(e,Ann): fields=(e.term,e.ty)
    else: raise TypeError(type(e))
    return frozenset().union(*(all_names(x) for x in fields))


def fresh(used: frozenset[str], base: str) -> str:
    i=0
    while f'{base}_{i}' in used: i+=1
    return f'{base}_{i}'


def subst(e:Expr, name:str, replacement:Expr) -> Expr:
    """Capture-free substitution, including J's two jointly scoped binders."""
    if isinstance(e,Var): return replacement if e.name==name else e
    if isinstance(e,(Sort,Unit,Star)): return e
    repl_free=free(replacement)
    def binder(v:str, body:Expr, *, domain:Expr, cls):
        dom=subst(domain,name,replacement)
        if v==name: return cls(v,dom,body)
        if name not in free(body): return cls(v,dom,body)
        if v in repl_free:
            v2=fresh(all_names(body)|all_names(replacement)|{name,v},v)
            body=subst(body,v,Var(v2));v=v2
        return cls(v,dom,subst(body,name,replacement))
    if isinstance(e,Pi): return binder(e.var,e.codomain,domain=e.domain,cls=Pi)
    if isinstance(e,Lam): return binder(e.var,e.body,domain=e.domain,cls=Lam)
    if isinstance(e,Sigma): return binder(e.var,e.codomain,domain=e.domain,cls=Sigma)
    if isinstance(e,Let):
        t=subst(e.ty,name,replacement); value=subst(e.value,name,replacement)
        if name==e.var: return Let(e.var,t,value,e.body)
        if name not in free(e.body): return Let(e.var,t,value,e.body)
        if e.var in repl_free:
            v2=fresh(all_names(e.body)|all_names(replacement)|{name,e.var},e.var)
            return Let(v2,t,value,subst(subst(e.body,e.var,Var(v2)),name,replacement))
        return Let(e.var,t,value,subst(e.body,name,replacement))
    if isinstance(e,J):
        ty=subst(e.ty,name,replacement); a=subst(e.anchor,name,replacement)
        d=subst(e.base,name,replacement); b=subst(e.target,name,replacement)
        q=subst(e.path,name,replacement)
        motive=e.motive;y=e.y;p=e.p
        if name not in (y,p) and name in free(motive):
            used=all_names(motive)|all_names(replacement)|{name,y,p}
            if y in repl_free:
                ynew=fresh(used,y);used=used|{ynew}
                motive=subst(motive,y,Var(ynew));y=ynew
            if p in repl_free:
                pnew=fresh(used,p)
                motive=subst(motive,p,Var(pnew));p=pnew
            motive=subst(motive,name,replacement)
        return J(ty,a,y,p,motive,d,b,q)
    if isinstance(e,App): return App(subst(e.function,name,replacement),subst(e.argument,name,replacement))
    if isinstance(e,Pair): return Pair(*(subst(x,name,replacement) for x in (e.first,e.second,e.sigma)))
    if isinstance(e,Fst): return Fst(subst(e.pair,name,replacement))
    if isinstance(e,Snd): return Snd(subst(e.pair,name,replacement))
    if isinstance(e,Id): return Id(*(subst(x,name,replacement) for x in (e.ty,e.left,e.right)))
    if isinstance(e,Refl): return Refl(subst(e.ty,name,replacement),subst(e.value,name,replacement))
    if isinstance(e,Ann): return Ann(subst(e.term,name,replacement),subst(e.ty,name,replacement))
    raise TypeError(type(e))


def alpha_key(e:Expr, bound:tuple[str,...]=()) -> tuple:
    if isinstance(e,Var):
        return ('bound',len(bound)-1-bound[::-1].index(e.name)) if e.name in bound else ('free',e.name)
    if isinstance(e,Sort): return ('sort',e.level)
    if isinstance(e,(Unit,Star)): return (type(e).__name__,)
    if isinstance(e,(Pi,Sigma,Lam)):
        b=e.body if isinstance(e,Lam) else e.codomain
        return (type(e).__name__,alpha_key(e.domain,bound),alpha_key(b,bound+(e.var,)))
    if isinstance(e,Let):
        return ('let',alpha_key(e.ty,bound),alpha_key(e.value,bound),alpha_key(e.body,bound+(e.var,)))
    if isinstance(e,J):
        return ('J',alpha_key(e.ty,bound),alpha_key(e.anchor,bound),
                alpha_key(e.motive,bound+(e.y,e.p)),alpha_key(e.base,bound),
                alpha_key(e.target,bound),alpha_key(e.path,bound))
    if isinstance(e,App): parts=(e.function,e.argument)
    elif isinstance(e,Pair): parts=(e.first,e.second,e.sigma)
    elif isinstance(e,(Fst,Snd)): parts=(e.pair,)
    elif isinstance(e,Id): parts=(e.ty,e.left,e.right)
    elif isinstance(e,Refl): parts=(e.ty,e.value)
    elif isinstance(e,Ann): parts=(e.term,e.ty)
    else: raise TypeError(type(e))
    return (type(e).__name__,*(alpha_key(x,bound) for x in parts))


class Budget:
    def __init__(self, steps:int=12000):
        if steps<1: raise ValueError('positive reduction budget required')
        self.remaining=steps
    def tick(self):
        self.remaining-=1
        if self.remaining<0: raise Unknown('reduction budget exhausted')


def normalize(e:Expr, budget:Budget|None=None) -> Expr:
    """Normalizes typed/untypechecked syntax for reference comparisons only.

    Never use convergence of this untrusted evaluator to admit a proof.
    """
    b=budget if budget is not None else Budget()
    def go(t:Expr)->Expr:
        b.tick()
        if isinstance(t,(Var,Sort,Unit,Star)): return t
        if isinstance(t,(Pi,Lam,Sigma)):
            dom=go(t.domain)
            body=go(t.body if isinstance(t,Lam) else t.codomain)
            return type(t)(t.var,dom,body)
        if isinstance(t,Let): return go(subst(t.body,t.var,go(t.value)))
        if isinstance(t,Ann): return go(t.term)
        if isinstance(t,App):
            fn=go(t.function); arg=go(t.argument)
            if isinstance(fn,Lam): return go(subst(fn.body,fn.var,arg))
            return App(fn,arg)
        if isinstance(t,Pair): return Pair(go(t.first),go(t.second),go(t.sigma))
        if isinstance(t,(Fst,Snd)):
            pair=go(t.pair)
            if isinstance(pair,Pair): return pair.first if isinstance(t,Fst) else pair.second
            return type(t)(pair)
        if isinstance(t,Id): return Id(go(t.ty),go(t.left),go(t.right))
        if isinstance(t,Refl): return Refl(go(t.ty),go(t.value))
        if isinstance(t,J):
            path=go(t.path); a=go(t.anchor); target=go(t.target)
            if isinstance(path,Refl) and alpha_key(path.value)==alpha_key(a) and alpha_key(target)==alpha_key(a):
                return go(t.base)
            return J(go(t.ty),a,t.y,t.p,go(t.motive),go(t.base),target,path)
        raise TypeError(type(t))
    return go(e)


def convertible(a:Expr,b:Expr, *, budget:int=12000)->bool:
    quota=Budget(budget)
    return alpha_key(normalize(a,quota))==alpha_key(normalize(b,quota))


def _fresh_binder(ctx:Context,var:str):
    if not var or any(n==var for n,_ in ctx): raise KernelError(f'nonfresh or empty binder: {var!r}')


def extend(ctx:Context,var:str,ty:Expr)->Context:
    _fresh_binder(ctx,var)
    if not isinstance(synth(ctx,ty),Sort): raise KernelError(f'ill-formed context type for {var}')
    return ctx+((var,ty),)


def type_level(ctx:Context,t:Expr)->int:
    result=synth(ctx,t)
    if not isinstance(result,Sort): raise KernelError(f'not a type: {t!r}')
    return result.level


def check(ctx:Context,t:Expr,expected:Expr):
    got=synth(ctx,t)
    if not convertible(got,expected):
        raise KernelError(f'type mismatch, got {got!r}, expected {expected!r}')


def synth(ctx:Context,t:Expr)->Expr:
    if isinstance(t,Var):
        for name,ty in reversed(ctx):
            if name==t.name: return ty
        raise KernelError(f'unknown variable: {t.name!r}')
    if isinstance(t,Sort):
        if not isinstance(t.level,int) or t.level<0 or t.level>256: raise KernelError('invalid universe')
        return Sort(t.level+1)
    if isinstance(t,Unit): return Sort(0)
    if isinstance(t,Star): return Unit()
    if isinstance(t,(Pi,Sigma)):
        u=type_level(ctx,t.domain)
        v=type_level(extend(ctx,t.var,t.domain),t.codomain)
        return Sort(max(u,v))
    if isinstance(t,Lam):
        body_type=synth(extend(ctx,t.var,t.domain),t.body)
        return Pi(t.var,t.domain,body_type)
    if isinstance(t,App):
        fn_type=normalize(synth(ctx,t.function))
        if not isinstance(fn_type,Pi): raise KernelError('application of non-function')
        check(ctx,t.argument,fn_type.domain)
        return subst(fn_type.codomain,fn_type.var,t.argument)
    if isinstance(t,Pair):
        sigma=normalize(t.sigma)
        if not isinstance(sigma,Sigma): raise KernelError('pair annotation is not Sigma')
        type_level(ctx,t.sigma)
        check(ctx,t.first,sigma.domain)
        check(ctx,t.second,subst(sigma.codomain,sigma.var,t.first))
        return t.sigma
    if isinstance(t,Fst):
        ty=normalize(synth(ctx,t.pair))
        if not isinstance(ty,Sigma): raise KernelError('fst expects Sigma')
        return ty.domain
    if isinstance(t,Snd):
        ty=normalize(synth(ctx,t.pair))
        if not isinstance(ty,Sigma): raise KernelError('snd expects Sigma')
        return subst(ty.codomain,ty.var,Fst(t.pair))
    if isinstance(t,Id):
        level=type_level(ctx,t.ty)
        check(ctx,t.left,t.ty);check(ctx,t.right,t.ty)
        return Sort(level)
    if isinstance(t,Refl):
        type_level(ctx,t.ty);check(ctx,t.value,t.ty)
        return Id(t.ty,t.value,t.value)
    if isinstance(t,J):
        type_level(ctx,t.ty);check(ctx,t.anchor,t.ty)
        ctx_y=extend(ctx,t.y,t.ty)
        eq_ty=Id(t.ty,t.anchor,Var(t.y))
        ctx_yp=extend(ctx_y,t.p,eq_ty)
        type_level(ctx_yp,t.motive)
        at_base=subst(subst(t.motive,t.p,Refl(t.ty,t.anchor)),t.y,t.anchor)
        check(ctx,t.base,at_base)
        check(ctx,t.target,t.ty)
        check(ctx,t.path,Id(t.ty,t.anchor,t.target))
        return subst(subst(t.motive,t.p,t.path),t.y,t.target)
    if isinstance(t,Let):
        type_level(ctx,t.ty);check(ctx,t.value,t.ty)
        body_type=synth(extend(ctx,t.var,t.ty),t.body)
        return subst(body_type,t.var,t.value)
    if isinstance(t,Ann):
        type_level(ctx,t.ty);check(ctx,t.term,t.ty)
        return t.ty
    raise KernelError(f'unsupported term: {t!r}')


def check_closed(term:Expr,expected:Expr):
    if free(term) or free(expected): raise KernelError('closed theorem contains free variables')
    type_level((),expected)
    check((),term,expected)
