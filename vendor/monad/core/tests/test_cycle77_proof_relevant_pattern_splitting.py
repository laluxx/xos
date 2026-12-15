"""Cycle 77: typed-equation / certified-origin source contracts and independent oracle.

The Python oracle is deliberately independent and does not execute Monad. It
probes acceptance/rejection invariants, not mechanical type-theoretic soundness.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import random
import unittest

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "Syntax/Agda/Core"
NEW = (
    "Syntax/PatternProblems.mon",
    "Rules/ConstructorSeparation.mon",
    "Rules/EquationRefinement.mon",
    "Rules/PatternEquivalences.mon",
    "Checkers/ProofRelevantUnifier.mon",
    "Checkers/KernelPatternSplitting.mon",
)
MODIFIED = (
    "Syntax/KernelSignature.mon",
    "Rules/CheckedIndexEquations.mon",
    "Checkers/IndexedCoverage.mon",
)


def read(name: str) -> str:
    return (SRC / name).read_text(encoding="utf-8")


@dataclass(frozen=True)
class Family:
    origin: int
    constructors: tuple[int, ...]
    kind: str = "formed-indexed"


@dataclass(frozen=True)
class TypedEquation:
    left: tuple
    right: tuple
    well_typed: bool = True


class Reject(ValueError):
    pass


@dataclass(frozen=True)
class Kernel:
    globals: frozenset[int]
    families: tuple[Family, ...] = ()

    def admit(self, family: Family):
        keys = (family.origin,) + family.constructors
        occupied = self.globals | frozenset(k for f in self.families for k in (f.origin,) + f.constructors)
        if len(set(keys)) != len(keys) or set(keys) & occupied:
            raise Reject("nominal collision")
        return Kernel(self.globals, self.families + (family,))

    def resolve(self, ident):
        found = [f for f in self.families if f.origin == ident]
        if len(found) != 1:
            raise Reject("family not uniquely admitted")
        return found[0]


def typed_unify(equations: tuple[TypedEquation, ...]):
    pending, proposals = [], []
    for eq in equations:
        if not eq.well_typed:
            raise Reject("ill-typed equation")
        if eq.left == eq.right:
            continue
        if len(eq.left) == 2 and eq.left[0] == "var" and eq.left not in eq.right:
            proposals.append(eq)
            pending.append(eq)  # a proposal is NOT an equivalence proof
        else:
            pending.append(eq)
    return tuple(pending), tuple(proposals)


def split(kernel: Kernel, family: int, equations, branches, *, permitted_impossible=()):
    declared = kernel.resolve(family)
    pending, proposals = typed_unify(tuple(equations))
    if len(set(branches)) != len(branches):
        raise Reject("duplicate branch")
    if not set(branches) <= set(declared.constructors):
        raise Reject("extraneous constructor")
    absent = set(declared.constructors) - set(branches)
    if absent:
        # The oracle never forges disjointness certificates: an absence is
        # rejectable even if two RAW constructor tags happen to differ.
        raise Reject("unproved omitted branch")
    return (declared.origin, tuple(branches), pending, proposals)


class SourceContracts(unittest.TestCase):
    def test_substantial_monad_implementation(self):
        self.assertGreater(sum(len(read(f).splitlines()) for f in NEW), 650)
        for name in NEW + MODIFIED:
            self.assertIn("module Syntax.Agda.Core.", read(name))
            self.assertNotIn("undefined", read(name))

    def test_one_canonical_term_and_signature(self):
        for name in NEW:
            self.assertIn("import Syntax.Agda.Core.Syntax.", read(name))
        self.assertIn("KernelSignature Σ keys", read("Syntax/PatternProblems.mon"))
        self.assertIn("IndexedMember kernel family", read("Syntax/PatternProblems.mon"))
        self.assertIn("kernel-globals kernel", read("Syntax/PatternProblems.mon"))

    def test_typed_unification_is_not_bool_authority(self):
        s = read("Checkers/ProofRelevantUnifier.mon")
        for required in ("TypedFlexibleSolution", "solve-flexible", "HasProposals", "UnifierIncomplete", "ReflexiveUnifier", "check-equations", "certify-unifier"):
            self.assertIn(required, s)
        self.assertNotIn("Right (UnifierSolved trace", s.split("| Nothing → Right")[1])

    def test_derivation_preserving_refinement(self):
        s = read("Rules/EquationRefinement.mon")
        for needle in ("DeletedReflexive", "RetainedEquation", "ReflexiveTrace", "certify-reflexive", "EquationEquivalence"):
            self.assertIn(needle, s)
        self.assertIn("RetainedEquation (MakeEquation A lhs rhs proof)", s)

    def test_constructor_identity_cannot_certify_disjointness(self):
        s = read("Rules/ConstructorSeparation.mon")
        self.assertIn("KernelSignature Σ keys", s)
        self.assertIn("ConstructorNoConfusion", s)
        self.assertIn("OriginSeparation kernel left right", s)
        self.assertNotIn("NoConfusionFromNames", s)
        self.assertIn("FormedIndexed Σ family", s)

    def test_open_splitting_needs_exact_coverage(self):
        s = read("Checkers/KernelPatternSplitting.mon")
        for needle in ("resolve-pattern-problem", "check-formed-arm-identifiers", "compile-complete", "check-typed-indexed-case", "ExactButUnresolved"):
            self.assertIn(needle, s)

    def test_dependent_equivalence_is_not_raw_substitution(self):
        s = read("Rules/PatternEquivalences.mon")
        for needle in ("TypedPatternMap", "PatternEquivalence", "DependentSubstitutionPreservation", "HigherDimensionalInjectivity", "WithoutKDeletionAdmissibility"):
            self.assertIn(needle, s)

    def test_existing_functions_enriched(self):
        self.assertIn("resolve-indexed-origin", read("Syntax/KernelSignature.mon"))
        self.assertIn("equation-count", read("Rules/CheckedIndexEquations.mon"))
        self.assertIn("preview-typed-coverage", read("Checkers/IndexedCoverage.mon"))

    def test_proof_candidate_without_holes(self):
        p = (ROOT / "proofs/Cycle77/ReflexiveEquationTraces.agda").read_text()
        for needle in ("--without-K", "AllDeleted", "noRemaining", "appendDeleted", "appendLength"):
            self.assertIn(needle, p)
        self.assertNotIn("postulate :", p)
        self.assertNotIn("{!!}", p)


class IndependentFiniteOracle(unittest.TestCase):
    def setUp(self):
        self.kernel = Kernel(frozenset({1, 2})).admit(Family(10, (11, 12, 13)))

    def test_empty_equations_and_exact_coverage(self):
        self.assertEqual(split(self.kernel, 10, (), (13, 12, 11))[:2], (10, (13, 12, 11)))

    def test_reflexive_deletion(self):
        eq = TypedEquation(("con", 11), ("con", 11))
        self.assertFalse(split(self.kernel, 10, (eq,), (11, 12, 13))[2])

    def test_flexible_proposal_is_still_pending(self):
        eq = TypedEquation(("var", 1), ("con", 11))
        result = split(self.kernel, 10, (eq,), (11, 12, 13))
        self.assertEqual(result[2:], ((eq,), (eq,)))

    def test_invalid_equation_is_rejected(self):
        with self.assertRaises(Reject):
            split(self.kernel, 10, (TypedEquation(("con", 11), ("con", 12), False),), (11, 12, 13))

    def test_different_constructor_tags_are_not_absurdity_authority(self):
        eq = TypedEquation(("con", 11), ("con", 12))
        with self.assertRaises(Reject):
            split(self.kernel, 10, (eq,), (11, 12))

    def test_unresolved_equations_are_not_solved(self):
        eq = TypedEquation(("app", 50), ("app", 51))
        self.assertEqual(typed_unify((eq,))[0], (eq,))

    def test_unknown_family_and_duplicate_keys(self):
        with self.assertRaises(Reject):
            self.kernel.resolve(17)
        with self.assertRaises(Reject):
            self.kernel.admit(Family(23, (11, 24)))
        with self.assertRaises(Reject):
            self.kernel.admit(Family(22, (23, 23)))

    def test_missing_extra_duplicate_branches(self):
        for arms in ((11, 12), (11, 11, 12, 13), (11, 12, 13, 99)):
            with self.subTest(arms=arms), self.assertRaises(Reject):
                split(self.kernel, 10, (), arms)

    def test_random_exact_split_invariants(self):
        rng = random.Random(770077)
        for _ in range(1600):
            count = rng.randrange(1, 9)
            ids = tuple(range(100, 100 + count))
            k = Kernel(frozenset()).admit(Family(90, ids))
            arms = list(ids)
            rng.shuffle(arms)
            if rng.randrange(2):
                arms.pop()
                with self.assertRaises(Reject):
                    split(k, 90, (), arms)
            else:
                self.assertEqual(split(k, 90, (), arms)[:2], (90, tuple(arms)))

    def test_atomic_kernel_registration_oracle(self):
        original = self.kernel
        with self.assertRaises(Reject):
            current = self.kernel.admit(Family(30, (31,)))
            current = current.admit(Family(32, (31,)))
        self.assertEqual(original, self.kernel)


if __name__ == "__main__":
    unittest.main()
