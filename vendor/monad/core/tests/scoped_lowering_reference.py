"""Cycle 20 independent bridge: named DC candidates -> de Bruijn candidates.

This is only a *reference lowering*, never trusted proof admission.  A future
compiler lowering must recheck shadowing, freshness and the destination type.
"""
from __future__ import annotations
import dependent_core_reference as named
import scoped_kernel_reference as scoped


def lower(term:named.Expr,env:tuple[str,...]=())->scoped.Expr:
    if len(set(env))!=len(env):raise scoped.KernelError('duplicate context name')
    if isinstance(term,named.Var):
        if term.name not in env:raise scoped.KernelError(f'unbound variable {term.name!r}')
        return scoped.Var(len(env)-1-env.index(term.name))
    if isinstance(term,named.Sort):return scoped.Sort(term.level)
    if isinstance(term,named.Unit):return scoped.Unit()
    if isinstance(term,named.Star):return scoped.Star()
    if isinstance(term,(named.Pi,named.Lam,named.Sigma)):
        if term.var in env or not term.var:raise scoped.KernelError('nonfresh binder')
        body=term.body if isinstance(term,named.Lam) else term.codomain
        return ({named.Pi:scoped.Pi,named.Lam:scoped.Lam,named.Sigma:scoped.Sigma}[type(term)]
                (lower(term.domain,env),lower(body,env+(term.var,))))
    if isinstance(term,named.App):return scoped.App(lower(term.function,env),lower(term.argument,env))
    if isinstance(term,named.Pair):
        return scoped.Pair(lower(term.first,env),lower(term.second,env),lower(term.sigma,env))
    if isinstance(term,(named.Fst,named.Snd)):
        return (scoped.Fst if isinstance(term,named.Fst) else scoped.Snd)(lower(term.pair,env))
    if isinstance(term,named.Id):return scoped.Id(lower(term.ty,env),lower(term.left,env),lower(term.right,env))
    if isinstance(term,named.Refl):return scoped.Refl(lower(term.ty,env),lower(term.value,env))
    if isinstance(term,named.J):
        if len({term.y,term.p})!=2 or any(x in env or not x for x in (term.y,term.p)):
            raise scoped.KernelError('nonfresh J motive binders')
        return scoped.J(lower(term.ty,env),lower(term.anchor,env),
                        lower(term.motive,env+(term.y,term.p)),
                        lower(term.base,env),lower(term.target,env),lower(term.path,env))
    if isinstance(term,named.Let):
        if term.var in env or not term.var:raise scoped.KernelError('nonfresh let binder')
        return scoped.Let(lower(term.ty,env),lower(term.value,env),lower(term.body,env+(term.var,)))
    if isinstance(term,named.Ann):return scoped.Ann(lower(term.term,env),lower(term.ty,env))
    raise scoped.KernelError(f'unsupported lowering constructor: {type(term).__name__}')


def lower_context(ctx:named.Context)->scoped.Context:
    names:tuple[str,...]=()
    result:scoped.Context=()
    for name,ty in ctx:
        if not name or name in names:raise scoped.KernelError('duplicate context name')
        translated=lower(ty,names)
        result=scoped.extend(result,translated)
        names=names+(name,)
    return result
