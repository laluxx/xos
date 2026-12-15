"""Cycle 20: a *reference* de Bruijn λΠΣ𝒰Id checker with closure-based NbE.

Research prototype, not a trusted Monad kernel.  Everything admitted as a theorem
must ultimately be rechecked in the production language and kernel.  The source
uses a predicative, noncumulative *integer* universe fragment, no axiom K,
proof irrelevance, η, general recursion, delta, or equality reflection.

Conversion is β/Σ/J/ζ on well-scoped, well-typed candidates.  A finite work
budget prevents runaway processing; exhaustion raises Unknown, never success
or negative proof.  Context bindings are oldest-to-newest; Var(0) points to
its latest binder.  Context types are stored in their *prefix* contexts.
"""
from __future__ import annotations
from dataclasses import dataclass

class KernelError(ValueError): pass
class Unknown(KernelError): pass

@dataclass(frozen=True)
class Var: index: int
@dataclass(frozen=True)
class Sort: level: int
@dataclass(frozen=True)
class Pi:
    domain: 'Expr'
    codomain: 'Expr'
@dataclass(frozen=True)
class Lam:
    domain: 'Expr'
    body: 'Expr'
@dataclass(frozen=True)
class App:
    function: 'Expr'
    argument: 'Expr'
@dataclass(frozen=True)
class Sigma:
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
    motive: 'Expr'  # Γ,y:A,p:Id A a y ⊢ motive (index 0=p, 1=y)
    base: 'Expr'
    target: 'Expr'
    path: 'Expr'
@dataclass(frozen=True)
class Let:
    ty: 'Expr'
    value: 'Expr'
    body: 'Expr'
@dataclass(frozen=True)
class Ann:
    term: 'Expr'
    ty: 'Expr'

Expr = Var | Sort | Pi | Lam | App | Sigma | Pair | Fst | Snd | Unit | Star | Id | Refl | J | Let | Ann
Context = tuple[Expr, ...]


def _walk(e: Expr, depth: int, on_var) -> Expr:
    """Binder-sensitive structural traversal shared by shifting and substitution."""
    if isinstance(e, Var): return on_var(e.index,depth)
    if isinstance(e,(Sort,Unit,Star)): return e
    if isinstance(e,(Pi,Lam,Sigma)):
        return type(e)(_walk(e.domain,depth,on_var),_walk(e.codomain if not isinstance(e,Lam) else e.body,depth+1,on_var))
    if isinstance(e,Let):
        return Let(_walk(e.ty,depth,on_var),_walk(e.value,depth,on_var),_walk(e.body,depth+1,on_var))
    if isinstance(e,J):
        return J(_walk(e.ty,depth,on_var),_walk(e.anchor,depth,on_var),
                 _walk(e.motive,depth+2,on_var),_walk(e.base,depth,on_var),
                 _walk(e.target,depth,on_var),_walk(e.path,depth,on_var))
    if isinstance(e,App): return App(_walk(e.function,depth,on_var),_walk(e.argument,depth,on_var))
    if isinstance(e,Pair):
        return Pair(_walk(e.first,depth,on_var),_walk(e.second,depth,on_var),_walk(e.sigma,depth,on_var))
    if isinstance(e,(Fst,Snd)): return type(e)(_walk(e.pair,depth,on_var))
    if isinstance(e,Id): return Id(*(_walk(x,depth,on_var) for x in (e.ty,e.left,e.right)))
    if isinstance(e,Refl): return Refl(_walk(e.ty,depth,on_var),_walk(e.value,depth,on_var))
    if isinstance(e,Ann): return Ann(_walk(e.term,depth,on_var),_walk(e.ty,depth,on_var))
    raise KernelError(f'unknown constructor: {type(e).__name__}')


def scoped(e:Expr,n:int)->bool:
    if n<0: raise ValueError('negative scope')
    try:
        def validate(i,d):
            if type(i) is not int or i<0 or i>=n+d: raise KernelError(f'index #{i} out of Fin {n+d}')
            return Var(i)
        _walk(e,0,validate)
        return True
    except KernelError: return False


def require_scoped(e:Expr,n:int)->None:
    if not scoped(e,n): raise KernelError(f'ill-scoped term at Γ length {n}')


def shift(e:Expr,by:int,cutoff:int=0)->Expr:
    if cutoff<0: raise ValueError('negative cutoff')
    def rename(i,d):
        if i<cutoff+d: return Var(i)  # locally bound variable: untouched
        j=i+by
        if j<d or j<0: raise KernelError('shift would capture/erase a bound variable')
        return Var(j)
    return _walk(e,0,rename)


def instantiate(e:Expr,replacements:tuple[Expr,...])->Expr:
    """Simultaneous *top-binder* substitution.

    (Var 0, Var 1, ... Var k-1) ↦ replacements, and older variables
    decrease by k.  Under d binders, replacement terms are shifted by d.
    In particular J's motive substitutes (path,target), not the reverse.
    """
    k=len(replacements)
    def replace(i,d):
        if i<d: return Var(i)
        j=i-d
        if j<k: return shift(replacements[j],d)
        return Var(i-k)
    return _walk(e,0,replace)


class Fuel:
    def __init__(self,amount:int=50000):
        if amount<1: raise ValueError('positive work budget required')
        self.remaining=amount
    def tick(self):
        self.remaining-=1
        if self.remaining<0: raise Unknown('reference normalization/checking budget exhausted')


# Denotational values use de Bruijn LEVELS for neutral variables and
# de Bruijn INDICES for surface syntax.  No raw substitution inside NbE.
@dataclass(frozen=True)
class Closure:
    env: tuple['Value',...]
    body: Expr
@dataclass(frozen=True)
class VSort: level:int
@dataclass(frozen=True)
class VPi:
    domain: 'Value'
    codomain: Closure
@dataclass(frozen=True)
class VLam:
    domain: 'Value'
    body: Closure
@dataclass(frozen=True)
class VSigma:
    domain: 'Value'
    codomain: Closure
@dataclass(frozen=True)
class VPair:
    first: 'Value'
    second: 'Value'
    sigma: 'Value'
@dataclass(frozen=True)
class VUnit: pass
@dataclass(frozen=True)
class VStar: pass
@dataclass(frozen=True)
class VId:
    ty: 'Value'
    left: 'Value'
    right: 'Value'
@dataclass(frozen=True)
class VRefl:
    ty: 'Value'
    value: 'Value'
@dataclass(frozen=True)
class NVar: level:int
@dataclass(frozen=True)
class NApp:
    function:'Neutral'
    argument:'Value'
@dataclass(frozen=True)
class NFst: pair:'Neutral'
@dataclass(frozen=True)
class NSnd: pair:'Neutral'
@dataclass(frozen=True)
class NJ:
    ty:'Value'
    anchor:'Value'
    motive: Closure
    base:'Value'
    target:'Value'
    path:'Neutral'
@dataclass(frozen=True)
class VNeutral: neutral:'Neutral'

Neutral = NVar | NApp | NFst | NSnd | NJ
Value = VSort | VPi | VLam | VSigma | VPair | VUnit | VStar | VId | VRefl | VNeutral


def _apply_closure(c:Closure,v:Value,f:Fuel)->Value:
    return _eval(c.body,c.env+(v,),f)


def _app(v:Value,arg:Value,f:Fuel)->Value:
    f.tick()
    if isinstance(v,VLam): return _apply_closure(v.body,arg,f)
    if isinstance(v,VNeutral): return VNeutral(NApp(v.neutral,arg))
    raise KernelError('normalization applied non-function')


def _fst(v:Value,f:Fuel)->Value:
    f.tick()
    if isinstance(v,VPair):return v.first
    if isinstance(v,VNeutral):return VNeutral(NFst(v.neutral))
    raise KernelError('normalization projected non-pair')


def _snd(v:Value,f:Fuel)->Value:
    f.tick()
    if isinstance(v,VPair):return v.second
    if isinstance(v,VNeutral):return VNeutral(NSnd(v.neutral))
    raise KernelError('normalization projected non-pair')


def _eval(t:Expr,env:tuple[Value,...],f:Fuel)->Value:
    f.tick()
    if isinstance(t,Var):
        if type(t.index) is not int or t.index<0 or t.index>=len(env): raise KernelError('out of scope in evaluation')
        return env[-1-t.index]
    if isinstance(t,Sort):return VSort(t.level)
    if isinstance(t,Unit):return VUnit()
    if isinstance(t,Star):return VStar()
    if isinstance(t,Pi):return VPi(_eval(t.domain,env,f),Closure(env,t.codomain))
    if isinstance(t,Lam):return VLam(_eval(t.domain,env,f),Closure(env,t.body))
    if isinstance(t,Sigma):return VSigma(_eval(t.domain,env,f),Closure(env,t.codomain))
    if isinstance(t,App):return _app(_eval(t.function,env,f),_eval(t.argument,env,f),f)
    if isinstance(t,Pair):return VPair(_eval(t.first,env,f),_eval(t.second,env,f),_eval(t.sigma,env,f))
    if isinstance(t,Fst):return _fst(_eval(t.pair,env,f),f)
    if isinstance(t,Snd):return _snd(_eval(t.pair,env,f),f)
    if isinstance(t,Id):return VId(_eval(t.ty,env,f),_eval(t.left,env,f),_eval(t.right,env,f))
    if isinstance(t,Refl):return VRefl(_eval(t.ty,env,f),_eval(t.value,env,f))
    if isinstance(t,J):
        ty=_eval(t.ty,env,f);anchor=_eval(t.anchor,env,f)
        base=_eval(t.base,env,f);target=_eval(t.target,env,f)
        path=_eval(t.path,env,f)
        if isinstance(path,VRefl):
            # J β is valid only when the endpoint and reflexivity witness
            # convert to the anchor. Reject malformed raw terms rather than
            # letting an unchecked evaluator manufacture a conversion.
            here=len(env)
            if (_quote(anchor,here,f)!=_quote(path.value,here,f) or
                _quote(target,here,f)!=_quote(path.value,here,f)):
                raise KernelError('ill-formed reflexivity endpoint in J')
            return base
        if isinstance(path,VNeutral):return VNeutral(NJ(ty,anchor,Closure(env,t.motive),base,target,path.neutral))
        raise KernelError('J path is neither refl nor neutral')
    if isinstance(t,Let): return _eval(t.body,env+(_eval(t.value,env,f),),f)
    if isinstance(t,Ann):return _eval(t.term,env,f)
    raise KernelError(f'unsupported evaluation node {t!r}')


def _quote(v:Value,depth:int,f:Fuel)->Expr:
    f.tick()
    if isinstance(v,VSort):return Sort(v.level)
    if isinstance(v,VUnit):return Unit()
    if isinstance(v,VStar):return Star()
    if isinstance(v,VPi):
        x=VNeutral(NVar(depth))
        return Pi(_quote(v.domain,depth,f),_quote(_apply_closure(v.codomain,x,f),depth+1,f))
    if isinstance(v,VLam):
        x=VNeutral(NVar(depth))
        return Lam(_quote(v.domain,depth,f),_quote(_apply_closure(v.body,x,f),depth+1,f))
    if isinstance(v,VSigma):
        x=VNeutral(NVar(depth))
        return Sigma(_quote(v.domain,depth,f),_quote(_apply_closure(v.codomain,x,f),depth+1,f))
    if isinstance(v,VPair):return Pair(_quote(v.first,depth,f),_quote(v.second,depth,f),_quote(v.sigma,depth,f))
    if isinstance(v,VId):return Id(_quote(v.ty,depth,f),_quote(v.left,depth,f),_quote(v.right,depth,f))
    if isinstance(v,VRefl):return Refl(_quote(v.ty,depth,f),_quote(v.value,depth,f))
    if isinstance(v,VNeutral):return _quote_neutral(v.neutral,depth,f)
    raise KernelError('quote unsupported semantic value')


def _quote_neutral(n:Neutral,depth:int,f:Fuel)->Expr:
    f.tick()
    if isinstance(n,NVar):
        if n.level<0 or n.level>=depth:raise KernelError('unbound neutral level')
        return Var(depth-1-n.level)
    if isinstance(n,NApp):return App(_quote_neutral(n.function,depth,f),_quote(n.argument,depth,f))
    if isinstance(n,NFst):return Fst(_quote_neutral(n.pair,depth,f))
    if isinstance(n,NSnd):return Snd(_quote_neutral(n.pair,depth,f))
    if isinstance(n,NJ):
        y=VNeutral(NVar(depth));p=VNeutral(NVar(depth+1))
        motive=_eval(n.motive.body,n.motive.env+(y,p),f)
        return J(_quote(n.ty,depth,f),_quote(n.anchor,depth,f),
                 _quote(motive,depth+2,f),_quote(n.base,depth,f),
                 _quote(n.target,depth,f),_quote_neutral(n.path,depth,f))
    raise KernelError('quote unsupported neutral')


def normal(t:Expr,ctx_size:int=0,*,fuel:int=50000)->Expr:
    require_scoped(t,ctx_size)
    f=Fuel(fuel)
    env=tuple(VNeutral(NVar(i)) for i in range(ctx_size))
    return _quote(_eval(t,env,f),ctx_size,f)


def convertible(a:Expr,b:Expr,ctx_size:int=0,*,fuel:int=50000)->bool:
    require_scoped(a,ctx_size);require_scoped(b,ctx_size)
    quota=Fuel(fuel)
    env=tuple(VNeutral(NVar(i)) for i in range(ctx_size))
    return (_quote(_eval(a,env,quota),ctx_size,quota)==
            _quote(_eval(b,env,quota),ctx_size,quota))


def validate_context(ctx:Context)->None:
    """Recheck every prefix: a Context tuple is NOT trusted a priori."""
    for i,ty in enumerate(ctx):
        require_scoped(ty,i)
        if not isinstance(_synth(ctx[:i],ty),Sort):
            raise KernelError(f'context entry {i} is not a type')


def extend(ctx:Context,ty:Expr)->Context:
    require_scoped(ty,len(ctx))
    if not isinstance(synth(ctx,ty),Sort):raise KernelError('context extension requires a type')
    return ctx+(ty,)


def level_of(ctx:Context,ty:Expr)->int:
    result=synth(ctx,ty)
    if not isinstance(result,Sort):raise KernelError('expected a type')
    return result.level


def check(ctx:Context,t:Expr,expected:Expr)->None:
    validate_context(ctx)
    require_scoped(t,len(ctx));require_scoped(expected,len(ctx))
    got=synth(ctx,t)
    if not convertible(got,expected,len(ctx)):
        raise KernelError(f'judgment rejected: inferred {got!r}; expected {expected!r}')


def synth(ctx:Context,t:Expr)->Expr:
    validate_context(ctx)
    return _synth(ctx,t)

def _synth(ctx:Context,t:Expr)->Expr:
    require_scoped(t,len(ctx))
    if isinstance(t,Var):
        # Context types are written in their prefix; weaken across intervening binders.
        return shift(ctx[-1-t.index],t.index+1)
    if isinstance(t,Sort):
        if type(t.level) is not int or t.level<0 or t.level>1024:raise KernelError('invalid universe')
        return Sort(t.level+1)
    if isinstance(t,Unit):return Sort(0)
    if isinstance(t,Star):return Unit()
    if isinstance(t,(Pi,Sigma)):
        u=level_of(ctx,t.domain)
        v=level_of(extend(ctx,t.domain),t.codomain)
        return Sort(max(u,v))
    if isinstance(t,Lam):
        level_of(ctx,t.domain)
        codomain=synth(extend(ctx,t.domain),t.body)
        return Pi(t.domain,codomain)
    if isinstance(t,App):
        fn_type=normal(synth(ctx,t.function),len(ctx))
        if not isinstance(fn_type,Pi):raise KernelError('function must have Π type')
        check(ctx,t.argument,fn_type.domain)
        return instantiate(fn_type.codomain,(t.argument,))
    if isinstance(t,Pair):
        sigma=normal(t.sigma,len(ctx));level_of(ctx,t.sigma)
        if not isinstance(sigma,Sigma):raise KernelError('pair annotation must be Σ')
        check(ctx,t.first,sigma.domain)
        check(ctx,t.second,instantiate(sigma.codomain,(t.first,)))
        return t.sigma
    if isinstance(t,Fst):
        ty=normal(synth(ctx,t.pair),len(ctx))
        if not isinstance(ty,Sigma):raise KernelError('first projection requires Σ')
        return ty.domain
    if isinstance(t,Snd):
        ty=normal(synth(ctx,t.pair),len(ctx))
        if not isinstance(ty,Sigma):raise KernelError('second projection requires Σ')
        return instantiate(ty.codomain,(Fst(t.pair),))
    if isinstance(t,Id):
        u=level_of(ctx,t.ty);check(ctx,t.left,t.ty);check(ctx,t.right,t.ty)
        return Sort(u)
    if isinstance(t,Refl):
        level_of(ctx,t.ty);check(ctx,t.value,t.ty)
        return Id(t.ty,t.value,t.value)
    if isinstance(t,J):
        level_of(ctx,t.ty);check(ctx,t.anchor,t.ty)
        ctx_y=extend(ctx,t.ty)
        p_ty=Id(shift(t.ty,1),shift(t.anchor,1),Var(0))
        ctx_yp=extend(ctx_y,p_ty)
        level_of(ctx_yp,t.motive)
        expected_base=instantiate(t.motive,(Refl(t.ty,t.anchor),t.anchor))
        check(ctx,t.base,expected_base)
        check(ctx,t.target,t.ty)
        check(ctx,t.path,Id(t.ty,t.anchor,t.target))
        return instantiate(t.motive,(t.path,t.target))
    if isinstance(t,Let):
        level_of(ctx,t.ty);check(ctx,t.value,t.ty)
        return instantiate(synth(extend(ctx,t.ty),t.body),(t.value,))
    if isinstance(t,Ann):
        level_of(ctx,t.ty);check(ctx,t.term,t.ty)
        return t.ty
    raise KernelError(f'unsupported term {t!r}')


def check_closed(t:Expr,expected:Expr)->None:
    check((),t,expected)
