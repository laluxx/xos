"""Cycle 27: bounded, non-authoritative examples of Agda raw-syntax fusion laws.

The checker in Cycle 27 has *not* mechanized typing preservation.  Neither
structural equality nor two agreeing oracles can yield kernel evidence.
"""
from __future__ import annotations
from dataclasses import dataclass
import context_morphisms_reference as cm
import scoped_kernel_reference as sk
import typed_preservation_reference as independent
import independent_kernel_reference as ik

@dataclass(frozen=True)
class FusionObservation:
    law: str
    status: str  # AGREED_FINITE | COUNTEREXAMPLE | UNKNOWN
    # No proof/checked authority or coercion is exposed.


def _check(lhs: sk.Expr, rhs: sk.Expr, law: str, budget: int) -> FusionObservation:
    if type(budget) is not int or budget < 1:
        return FusionObservation(law, 'UNKNOWN')
    try:
        if lhs != rhs:
            return FusionObservation(law, 'COUNTEREXAMPLE')
        a = independent._tuple_tree(lhs)
        b = independent._tuple_tree(rhs)
        work = ik.Work(budget)
        # A separately represented structural comparison with a bounded
        # traversal (no normalisation/conversion). No proof is minted.
        def cmp(x, y):
            work.step()
            if type(x) is not tuple or type(y) is not tuple:
                return x == y
            return len(x) == len(y) and all(cmp(u,v) for u,v in zip(x,y))
        return FusionObservation(law, 'AGREED_FINITE' if cmp(a,b) else 'COUNTEREXAMPLE')
    except ik.Indeterminate:
        return FusionObservation(law, 'UNKNOWN')


def substitution_after_renaming(t:sk.Expr, r:cm.Renaming,
                                s:cm.Substitution, budget:int=10000):
    if r.target != s.source: raise cm.IllScoped('ρ and σ do not compose')
    lhs = cm.substitute(cm.rename(t,r),s)
    sr = cm.Substitution(r.source,s.target,tuple(s.images[i] for i in r.images))
    rhs = cm.substitute(t,sr)
    return _check(lhs,rhs,'σ⋆(ρ⋆t) = (σ∘ρ)⋆t',budget)


def renaming_after_substitution(t:sk.Expr, s:cm.Substitution,
                                r:cm.Renaming, budget:int=10000):
    if s.target != r.source: raise cm.IllScoped('σ and ρ do not compose')
    lhs = cm.rename(cm.substitute(t,s),r)
    rs = cm.Substitution(s.source,r.target,tuple(cm.rename(x,r) for x in s.images))
    rhs = cm.substitute(t,rs)
    return _check(lhs,rhs,'ρ⋆(t[σ]) = t[ρ∘σ]',budget)


def substitution_after_substitution(t:sk.Expr, s:cm.Substitution,
                                    u:cm.Substitution, budget:int=10000):
    if s.target != u.source: raise cm.IllScoped('σ and τ do not compose')
    lhs = cm.substitute(cm.substitute(t,s),u)
    rhs = cm.substitute(t,cm.compose_substitution(s,u))
    return _check(lhs,rhs,'(t[σ])[τ] = t[τ∘σ]',budget)


def rename_as_substitution(t:sk.Expr, r:cm.Renaming, budget:int=10000):
    lhs=cm.rename(t,r)
    rhs=cm.substitute(t,cm.renaming_as_substitution(r))
    return _check(lhs,rhs,'ρ⋆t = t[var∘ρ]',budget)


def double_lift_naturality(s:cm.Substitution,u:cm.Substitution):
    if s.target != u.source: raise cm.IllScoped('σ and τ do not compose')
    left=cm.lift_substitution(cm.lift_substitution(cm.compose_substitution(s,u)))
    right=cm.compose_substitution(cm.lift_substitution(cm.lift_substitution(s)),
                                  cm.lift_substitution(cm.lift_substitution(u)))
    return left==right
