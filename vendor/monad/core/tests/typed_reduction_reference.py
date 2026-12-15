"""Cycle 24 — explicitly typed root-step preservation experiments.

Only the listed λΠΣ𝒰Id computational rules are implemented. A checked
finite reduction is neither a general subject-reduction theorem nor a
certificate trusted by Monad. No catch-all conversion, axioms, or admission.
"""
from __future__ import annotations
from dataclasses import dataclass
import scoped_kernel_reference as sk
import context_morphisms_reference as cm

class NotRedex(ValueError): pass

@dataclass(frozen=True)
class CheckedStep:
    rule: str
    before: sk.Expr
    after: sk.Expr
    ty: sk.Expr


def reduce_root(term: sk.Expr, ctx_size: int) -> tuple[str, sk.Expr]:
    sk.require_scoped(term, ctx_size)
    if isinstance(term, sk.App) and isinstance(term.function, sk.Lam):
        return 'Π-β', sk.instantiate(term.function.body, (term.argument,))
    if isinstance(term, sk.Let):
        return 'ζ', sk.instantiate(term.body, (term.value,))
    if isinstance(term, sk.Fst) and isinstance(term.pair, sk.Pair):
        return 'Σ-β₁', term.pair.first
    if isinstance(term, sk.Snd) and isinstance(term.pair, sk.Pair):
        return 'Σ-β₂', term.pair.second
    if isinstance(term, sk.J) and isinstance(term.path, sk.Refl):
        # The raw J constructor is not itself evidence. Prevent an invalid
        # reflexivity endpoint from being reduced to an arbitrary base.
        if (not sk.convertible(term.anchor, term.path.value, ctx_size) or
                not sk.convertible(term.target, term.path.value, ctx_size)):
            raise sk.KernelError('J-β endpoint mismatch')
        return 'J-β', term.base
    raise NotRedex('no supported root reduction')


def check_step(ctx: sk.Context, term: sk.Expr) -> CheckedStep:
    """Type check both sides and test conversion; never issue a theorem."""
    sk.validate_context(ctx)
    ty = sk.synth(ctx, term)
    rule, after = reduce_root(term, len(ctx))
    sk.check(ctx, after, ty)
    if not sk.convertible(term, after, len(ctx)):
        raise sk.KernelError('reduction not convertible in reference semantics')
    return CheckedStep(rule, term, after, ty)


def transport_composition(source: sk.Context, middle: sk.Context, dest: sk.Context,
                          sigma: cm.Substitution, tau: cm.Substitution,
                          term: sk.Expr) -> tuple[sk.Expr, sk.Expr]:
    """Finite dependent substitution preservation under two morphisms."""
    cm.typed_substitution(source, middle, sigma)
    cm.typed_substitution(middle, dest, tau)
    first, _ = cm.typing_transport(source, middle, sigma, term)
    composed = cm.compose_substitution(sigma, tau)
    one, expected = cm.typing_transport(source, dest, composed, term)
    two, _ = cm.typing_transport(middle, dest, tau, first)
    if one != two:
        raise sk.KernelError('composition of typed transport diverges')
    sk.check(dest, one, expected)
    return one, expected
