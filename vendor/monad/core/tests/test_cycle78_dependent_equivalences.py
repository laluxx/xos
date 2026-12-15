"""Cycle 78: finite semantics oracle + structural integration audits.

This Python file does not execute Monad and is not a proof of soundness.
Its purpose is to catch lost dependent binders, bad substitutions, fake
inverse laws, and source wiring regressions before native monadc acceptance.
"""
from __future__ import annotations

from dataclasses import dataclass
from itertools import product
from pathlib import Path
import random
import re
import unittest

CORE = Path(__file__).resolve().parents[1]
AGDA = CORE / "Syntax/Agda/Core"
NEW = (
    "Syntax/DependentEquationTelescopes.mon",
    "Rules/TypedContextMaps.mon",
    "Rules/ContextEquivalences.mon",
    "Rules/EquationContextFormation.mon",
    "Checkers/DependentEquationUnifier.mon",
)
MODIFIED = (
    "Rules/PatternEquivalences.mon",
    "Rules/EquationRefinement.mon",
    "Checkers/ProofRelevantUnifier.mon",
    "Checkers/KernelPatternSplitting.mon",
)


class Unsound(ValueError):
    pass


@dataclass(frozen=True)
class Binder:
    domain: object  # function from earlier values to finite valid elements


@dataclass(frozen=True)
class Context:
    binders: tuple[Binder, ...]

    def values(self):
        states = [()]
        for binder in self.binders:
            states = [state + (value,)
                      for state in states for value in binder.domain(state)]
        return tuple(states)

    def well_typed(self, values):
        prefix = ()
        for binder, value in zip(self.binders, values):
            if value not in binder.domain(prefix):
                return False
            prefix += (value,)
        return len(prefix) == len(self.binders)


@dataclass(frozen=True)
class TypedMap:
    source: Context
    target: Context
    evaluate: object  # target assignment -> source assignment

    def __post_init__(self):
        for assignment in self.target.values():
            if not self.source.well_typed(self.evaluate(assignment)):
                raise Unsound("dependent substitution changes a variable's type")

    def compose(self, later: "TypedMap") -> "TypedMap":
        if self.target != later.source:
            raise Unsound("context maps cannot be composed at mismatching scopes")
        return TypedMap(self.source, later.target,
                        lambda values: self.evaluate(later.evaluate(values)))


def identity(context):
    return TypedMap(context, context, lambda values: values)


def check_equivalence(forward: TypedMap, backward: TypedMap):
    if forward.source != backward.target or forward.target != backward.source:
        raise Unsound("equivalence directions do not match")
    # Both composites must be inverse on every finite assignment.
    for values in forward.source.values():
        if backward.evaluate(forward.evaluate(values)) != values:
            raise Unsound("left inverse is missing")
    for values in forward.target.values():
        if forward.evaluate(backward.evaluate(values)) != values:
            raise Unsound("right inverse is missing")
    return True


def equation_extension(ctx: Context, type_of, left, right, proof_objects):
    """A proof binder is added; it is NOT erased because left == right."""
    for values in ctx.values():
        domain = type_of(values)
        if left(values) not in domain or right(values) not in domain:
            raise Unsound("ill-typed equation endpoints")
    return Context(ctx.binders + (Binder(lambda prefix: proof_objects(prefix)
                           if left(prefix) == right(prefix) else ()),))


class Cycle78StructuralTests(unittest.TestCase):
    def source(self, file):
        return (AGDA / file).read_text(encoding="utf-8")

    def test_all_five_substantial_modules_exist(self):
        for file in NEW:
            self.assertGreater(len(self.source(file).splitlines()), 75, file)

    def test_existing_unifier_and_case_layer_are_enriched(self):
        for file in MODIFIED:
            self.assertTrue((AGDA / file).exists(), file)
        self.assertIn("dependent-unifier", self.source(MODIFIED[2]))
        self.assertIn("CertifiedContextEquivalence", self.source(MODIFIED[3]))
        self.assertIn("CertifiedPatternTransport", self.source(MODIFIED[0]))

    def test_proof_binder_is_genuinely_sequential(self):
        src = self.source(NEW[0])
        self.assertIn("DependentEquationRequests (S n) m", src)
        self.assertIn("Extend Γ (Equal A lhs rhs)", src)
        self.assertIn("ValidExtend validΓ", src)
        self.assertIn("CheckedEquationsBind", src)
        self.assertNotIn("delete-reflexive-binder :", src)

    def test_context_map_is_indexed_by_existing_substitution(self):
        src = self.source(NEW[1])
        for required in ("Sub n m", "CMConsSubstitution t σ", "reindex σ A",
                         "HasType Σ Δ t", "CompositeContextMap", "ValidContext"):
            self.assertIn(required, src)

    def test_inverse_laws_required_in_both_directions(self):
        src = self.source(NEW[2])
        self.assertIn("compose σ τ", src)
        self.assertIn("compose τ σ", src)
        self.assertIn("PointwiseConversion", src)
        self.assertIn("convert-evidence", src)
        self.assertIn("reverse-equivalence", src)
        self.assertIn("compose-equivalences-checked", src)

    def test_dependent_trace_retains_original_contexts(self):
        src = self.source(NEW[4])
        self.assertIn("DependentUnifierTrace Σ (Extend Γ (Equal A lhs rhs)) rest", src)
        self.assertIn("EquationCandidate", src)
        self.assertIn("EquationUnresolved", src)
        self.assertIn("unify-dependent-requests", src)

    def test_no_unsafe_term_to_proof_casts(self):
        for f in NEW:
            source = "\n".join(line for line in self.source(f).split(";;; Code:", 1)[-1].splitlines()
                               if not line.lstrip().startswith(("|", ";")))
            for forbidden in ("unsafeCoerce", "postulate ", "axiom ", "assume-K", "admit-proof"):
                self.assertNotIn(forbidden, source, f)

    def test_proof_and_release_contract(self):
        self.assertTrue((CORE / "proofs/Cycle78/ContextMapFusion.agda").is_file())
        doc = (CORE / "docs/Cycle78-Dependent-Telescope-Equivalences.org").read_text()
        for required in ("without K", "monadc", "Cycle 79", "no-confusion"):
            self.assertIn(required.lower(), doc.lower())


class FiniteContextOracleTests(unittest.TestCase):
    def setUp(self):
        self.base = Context((Binder(lambda _: tuple(range(1, 5))),))
        self.dependent = Context((Binder(lambda _: tuple(range(1, 5))),
                                  Binder(lambda p: tuple(range(p[0])))))

    def test_dependent_context_has_correct_number_of_valuations(self):
        self.assertEqual(len(self.dependent.values()), 10)

    def test_identity_is_typed_in_every_context(self):
        for ctx in (Context(()), self.base, self.dependent):
            self.assertTrue(check_equivalence(identity(ctx), identity(ctx)))

    def test_dependent_projection_is_well_typed(self):
        proj = TypedMap(self.base, self.dependent, lambda xs: (xs[0],))
        self.assertEqual(proj.evaluate((4, 3)), (4,))

    def test_bad_substitution_is_rejected(self):
        with self.assertRaises(Unsound):
            TypedMap(self.dependent, self.base, lambda xs: (xs[0], xs[0]))

    def test_bad_lift_is_rejected(self):
        with self.assertRaises(Unsound):
            TypedMap(self.dependent, self.dependent,
                     lambda xs: (1, xs[1]))

    def test_composition_respects_dependent_field_domain(self):
        f = TypedMap(self.base, self.dependent, lambda xs: (xs[0],))
        g = identity(self.dependent)
        self.assertEqual(f.compose(g).evaluate((3, 2)), (3,))

    def test_noninvertible_projection_not_equivalence(self):
        f = TypedMap(self.base, self.dependent, lambda xs: (xs[0],))
        g = TypedMap(self.dependent, self.base, lambda xs: (xs[0], 0))
        with self.assertRaises(Unsound):
            check_equivalence(f, g)

    def test_both_inverse_laws_are_required(self):
        one = Context((Binder(lambda _: (0,)),))
        many = Context((Binder(lambda _: (0, 1)),))
        f = TypedMap(one, many, lambda _: (0,))
        g = TypedMap(many, one, lambda _: (0,))
        with self.assertRaises(Unsound):
            check_equivalence(f, g)

    def test_reflexive_proof_binder_cannot_be_erased(self):
        loops = equation_extension(self.base, lambda p: tuple(range(p[0])),
                                   lambda p: 0, lambda p: 0,
                                   lambda _: ("refl", "nontrivial-loop"))
        self.assertEqual(len(loops.values()), 8)
        projection = TypedMap(self.base, loops, lambda xs: xs[:1])
        section = TypedMap(loops, self.base, lambda xs: xs + ("refl",))
        with self.assertRaises(Unsound):
            check_equivalence(projection, section)

    def test_later_equation_can_depend_on_earlier_proof(self):
        base = Context(())
        first = equation_extension(base, lambda _: (0,), lambda _: 0,
                                   lambda _: 0, lambda _: ("r", "loop"))
        second = equation_extension(first, lambda p: ("x",) if p[0] == "r" else ("y",),
                                    lambda p: "x" if p[0] == "r" else "y",
                                    lambda p: "x" if p[0] == "r" else "y",
                                    lambda _: ("identity",))
        self.assertEqual(len(second.values()), 2)

    def test_wrong_endpoint_type_is_rejected(self):
        with self.assertRaises(Unsound):
            equation_extension(self.base, lambda _: (0,), lambda _: 42,
                               lambda _: 0, lambda _: ("refl",))

    def test_two_step_forward_backward_equivalences(self):
        a = Context((Binder(lambda _: (0, 1)), Binder(lambda _: (0, 1))))
        swap = TypedMap(a, a, lambda xs: (xs[1], xs[0]))
        self.assertTrue(check_equivalence(swap, swap))
        self.assertTrue(check_equivalence(swap.compose(swap), identity(a)))

    def test_random_context_maps_and_associativity(self):
        rng = random.Random(780527)
        ctx = Context((Binder(lambda _: tuple(range(5))),))
        funcs = [lambda x, offset=i: ((x[0] + offset) % 5,)
                 for i in range(5)]
        for _ in range(2400):
            i, j, k = [rng.randrange(5) for _ in range(3)]
            f, g, h = [TypedMap(ctx, ctx, funcs[t]) for t in (i, j, k)]
            for x in ctx.values():
                self.assertEqual(f.compose(g).compose(h).evaluate(x),
                                 f.compose(g.compose(h)).evaluate(x))
            backward = TypedMap(ctx, ctx, funcs[(-i) % 5])
            self.assertTrue(check_equivalence(f, backward))


if __name__ == "__main__":
    unittest.main()
