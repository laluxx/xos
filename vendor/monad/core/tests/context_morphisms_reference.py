"""Cycle 23: finite, executable context-morphism research model.

This is a reference semantics for *raw* λΠΣ𝒰Id terms, not a trusted kernel.
Maps are stored nearest-variable first (#0 first), using source and target
scope arities, and use a complete, binder-sensitive structural recursion.
Typed substitutions are *rechecked* against dependent source telescopes:
  for every #i:A in Γ,  Δ ⊢ σ(#i) : A[σ].
A context-morphism check is observational evidence, not proof construction.
"""
from __future__ import annotations
from dataclasses import dataclass
from typing import Callable
import scoped_kernel_reference as sk


class IllScoped(ValueError):
    pass


@dataclass(frozen=True)
class Renaming:
    source: int
    target: int
    images: tuple[int, ...]

    def __post_init__(self):
        if (type(self.source) is not int or type(self.target) is not int
                or self.source < 0 or self.target < 0
                or len(self.images) != self.source
                or any(type(i) is not int or i < 0 or i >= self.target
                       for i in self.images)):
            raise IllScoped('ill-formed Fin-indexed renaming')


@dataclass(frozen=True)
class Substitution:
    source: int
    target: int
    images: tuple[sk.Expr, ...]

    def __post_init__(self):
        if (type(self.source) is not int or type(self.target) is not int
                or self.source < 0 or self.target < 0
                or len(self.images) != self.source):
            raise IllScoped('ill-formed substitution arities')
        if any(not sk.scoped(e, self.target) for e in self.images):
            raise IllScoped('substitution image escapes destination scope')


def rename(term: sk.Expr, rho: Renaming) -> sk.Expr:
    sk.require_scoped(term, rho.source)
    def visit(e: sk.Expr, depth: int) -> sk.Expr:
        if isinstance(e, sk.Var):
            if e.index < depth:
                return e
            return sk.Var(rho.images[e.index - depth] + depth)
        return _rebuild(e, depth, visit)
    result = visit(term, 0)
    sk.require_scoped(result, rho.target)
    return result


def substitute(term: sk.Expr, sigma: Substitution) -> sk.Expr:
    sk.require_scoped(term, sigma.source)
    def visit(e: sk.Expr, depth: int) -> sk.Expr:
        if isinstance(e, sk.Var):
            if e.index < depth:
                return e
            return sk.shift(sigma.images[e.index - depth], depth)
        return _rebuild(e, depth, visit)
    result = visit(term, 0)
    sk.require_scoped(result, sigma.target)
    return result


def _rebuild(e: sk.Expr, d: int, go: Callable[[sk.Expr, int], sk.Expr]) -> sk.Expr:
    """No permissive fallback: exhaustively enumerate the 16 constructors."""
    if isinstance(e, (sk.Sort, sk.Unit, sk.Star)):
        return e
    if isinstance(e, sk.Pi):
        return sk.Pi(go(e.domain, d), go(e.codomain, d+1))
    if isinstance(e, sk.Lam):
        return sk.Lam(go(e.domain, d), go(e.body, d+1))
    if isinstance(e, sk.Sigma):
        return sk.Sigma(go(e.domain, d), go(e.codomain, d+1))
    if isinstance(e, sk.Let):
        return sk.Let(go(e.ty, d), go(e.value, d), go(e.body, d+1))
    if isinstance(e, sk.J):
        return sk.J(go(e.ty, d), go(e.anchor, d), go(e.motive, d+2),
                    go(e.base, d), go(e.target, d), go(e.path, d))
    if isinstance(e, sk.App):
        return sk.App(go(e.function, d), go(e.argument, d))
    if isinstance(e, sk.Pair):
        return sk.Pair(go(e.first, d), go(e.second, d), go(e.sigma, d))
    if isinstance(e, sk.Fst):
        return sk.Fst(go(e.pair, d))
    if isinstance(e, sk.Snd):
        return sk.Snd(go(e.pair, d))
    if isinstance(e, sk.Id):
        return sk.Id(go(e.ty, d), go(e.left, d), go(e.right, d))
    if isinstance(e, sk.Refl):
        return sk.Refl(go(e.ty, d), go(e.value, d))
    if isinstance(e, sk.Ann):
        return sk.Ann(go(e.term, d), go(e.ty, d))
    raise IllScoped(f'unsupported constructor {type(e).__name__}')


def identity_renaming(n: int) -> Renaming:
    return Renaming(n, n, tuple(range(n)))


def identity_substitution(n: int) -> Substitution:
    return Substitution(n, n, tuple(sk.Var(i) for i in range(n)))


def renaming_as_substitution(rho: Renaming) -> Substitution:
    return Substitution(rho.source, rho.target,
                        tuple(sk.Var(i) for i in rho.images))


def compose_renaming(rho: Renaming, tau: Renaming) -> Renaming:
    """Γ -ρ→ Δ -τ→ Θ, so (τ ∘ ρ)(i) = τ(ρ(i))."""
    if rho.target != tau.source:
        raise IllScoped('renaming composition does not connect')
    return Renaming(rho.source, tau.target,
                    tuple(tau.images[i] for i in rho.images))


def compose_substitution(sigma: Substitution, tau: Substitution) -> Substitution:
    if sigma.target != tau.source:
        raise IllScoped('substitution composition does not connect')
    return Substitution(sigma.source, tau.target,
                        tuple(substitute(image, tau) for image in sigma.images))


def lift_renaming(rho: Renaming) -> Renaming:
    return Renaming(rho.source+1, rho.target+1,
                    (0, *(i+1 for i in rho.images)))


def lift_substitution(sigma: Substitution) -> Substitution:
    return Substitution(sigma.source+1, sigma.target+1,
                        (sk.Var(0), *(sk.shift(e, 1) for e in sigma.images)))


def drop_newest(n: int) -> Renaming:
    """The canonical weakening Γ → Γ ▷ A: old variables shift by one."""
    return Renaming(n, n+1, tuple(i+1 for i in range(n)))


def typed_substitution(source: sk.Context, target: sk.Context,
                       sigma: Substitution) -> bool:
    """Recheck Γ⇒Δ telescope morphism; do not trust an arity-only map.

    A source entry at de Bruijn distance i lives in prefix Γ[:n-i-1].
    We first shift it forward by i+1 into Γ and then transport it to Δ.
    The target context is rechecked before any of its terms can be inferred.
    """
    if len(source) != sigma.source or len(target) != sigma.target:
        raise IllScoped('telescope arity mismatch')
    sk.validate_context(source)
    sk.validate_context(target)
    for i, image in enumerate(sigma.images):
        entry = sk.shift(source[-1-i], i+1)
        transported = substitute(entry, sigma)
        sk.check(target, image, transported)
    return True


def typed_renaming(source: sk.Context, target: sk.Context,
                   rho: Renaming) -> bool:
    return typed_substitution(source, target, renaming_as_substitution(rho))


def lift_typed(source: sk.Context, target: sk.Context,
               sigma: Substitution, domain: sk.Expr):
    """Extend Γ⇒Δ along source binder A by Δ ▷ A[σ]."""
    typed_substitution(source, target, sigma)
    src_ext = sk.extend(source, domain)
    target_domain = substitute(domain, sigma)
    dst_ext = sk.extend(target, target_domain)
    result = lift_substitution(sigma)
    typed_substitution(src_ext, dst_ext, result)
    return src_ext, dst_ext, result


def typing_transport(source: sk.Context, target: sk.Context,
                     sigma: Substitution, term: sk.Expr) -> tuple[sk.Expr, sk.Expr]:
    """Executable check of substitution lemma for ONE term and two telescopes.

    The return is DATA and does not carry kernel proof authority.
    """
    typed_substitution(source, target, sigma)
    ty = sk.synth(source, term)
    out = substitute(term, sigma)
    expected = substitute(ty, sigma)
    sk.check(target, out, expected)
    return out, expected
