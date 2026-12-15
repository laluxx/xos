"""Cycle 71: source integration and independent finite acceptance models.

These tests deliberately DO NOT pretend to run Monad source. They check
contracts against the exact Core, and exercise the *intended* conservative
indexed-coverage logic in a separate finite executable model. Native
acceptance is a distinct fail-closed gate.
"""
from __future__ import annotations

import itertools
import random
import re
import unittest
from dataclasses import dataclass
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
AGDA = CORE / 'Syntax/Agda/Core'


def source(name: str) -> str:
    return (AGDA / name).read_text(encoding='utf8')


@dataclass(frozen=True)
class Index:
    constructor: int | None
    args: tuple['Index', ...] = ()


def rigid_clash(a: Index, b: Index, admitted: frozenset[int] | None) -> bool:
    """Only an authenticated inventory permits exclusion by constructor head.

    An unknown variable, unadmitted symbol, or matching head remains possibly
    equal. Even an admitted constructor mismatch needs both declarations to
    belong to the very same trusted inventory.
    """
    return (admitted is not None and a.constructor is not None and
            b.constructor is not None and a.constructor in admitted and
            b.constructor in admitted and a.constructor != b.constructor)


def finite_coverage(
    expected: tuple[int, ...], provided: tuple[int, ...],
    indexes: dict[int, tuple[Index, Index]],
    admitted: frozenset[int] | None = None,
) -> bool:
    if len(set(expected)) != len(expected) or len(set(provided)) != len(provided):
        return False
    if set(indexes) != set(expected) or not set(provided).issubset(expected):
        return False
    return all(c in provided or rigid_clash(*indexes[c], admitted)
               for c in expected)


class SafetyAndSyntax(unittest.TestCase):
    def test_one_canonical_term_and_substitution_language(self):
        for module in AGDA.rglob('*.mon'):
            self.assertNotRegex(module.read_text(encoding='utf8'),
                                r'(?m)^\s*data\s+(?:SCExpr|Term)\s*::', module.name)
        self.assertIn('type Term n = SCExpr n', source('Syntax/Term.mon'))

    def test_self_occurrence_covers_all_new_forms(self):
        s = source('Rules/FamilySafety.mon')
        for constructor in ('NoConstructor', 'NoRecord', 'NoProjection', 'NoCase',
                            'NoJ', 'NoLet', 'NoPi', 'NoSigma', 'NoIdentity'):
            with self.subTest(constructor=constructor):
                self.assertIn(constructor, s)
        self.assertIn('occurs', source('Syntax/Parameters.mon'))

    def test_no_general_nested_positive_rule_sneaks_in(self):
        s = source('Rules/FamilySafety.mon')
        self.assertIn('DirectRecursive', s)
        self.assertIn('NonRecursiveField', s)
        self.assertNotIn('HigherOrderIsPositive', s)

    def test_constructor_clash_requires_checked_authority(self):
        s = source('Syntax/IndexConstraints.mon')
        for phrase in ('MemberConstructor', 'DistinctHeads', 'Apart left right',
                       'CheckedDisjointness inventory', 'RigidConflict',
                       'Undetermined', 'find-constructor-member'):
            self.assertIn(phrase, s)
        self.assertNotRegex(s, r'(?m)^\s*(?:True|False)\s*→\s*RigidConflict')

    def test_invalid_constructor_return_fails_explicitly(self):
        s = source('Syntax/IndexConstraints.mon')
        self.assertIn('Left (WrongReturnHead id)', s)
        self.assertNotIn('Nothing → AppliedFamily id []', s)

    def test_proof_indexed_family_staging(self):
        s = source('Checkers/FamilyAdmission.mon')
        for text in ('UniqueConstructors', 'NotConstructor', 'StagedFamily',
                     'stage-family', 'PendingInductives', 'stage-families',
                     'FamilyAdmissionObligation', 'HasType Σ Empty familyType'):
            self.assertIn(text, s)
        self.assertIn('MorePending pending (Proposed n family proof)', s)

    def test_pending_dependent_parameters_keep_constructor_inventory(self):
        s = source('Checkers/FamilyAdmission.mon')
        self.assertIn('family-constructor-ids (DataBind _ rest)', s)
        self.assertIn('pending-constructors (Proposed _ (DataBind _ rest) _)', s)

    def test_old_inductive_shape_wired_to_evidence(self):
        s = source('Checkers/InductiveShape.mon')
        self.assertIn('prove-family-shape = prove-safe-family', s)
        self.assertIn('prove-constructor-shape = prove-safe-constructor', s)

    def test_coverage_does_not_drop_unknown_or_unobserved_cases(self):
        s = source('Checkers/IndexedCoverage.mon')
        for name in ('MissingBlocked', 'MissingReachable', 'MissingObservation',
                     'ForeignObservation', 'IndexedCaseCandidate',
                     'check-observation-ids', 'unique-alternatives'):
            self.assertIn(name, s)
        self.assertIn('RigidConflict witness', s)

    def test_dependent_branch_goals_extend_environment_correctly(self):
        s = source('Checkers/DependentBranches.mon')
        for text in ('instantiate n motive (Con id arguments)',
                     'weaken-motive n motive', 'weaken-terms n arguments',
                     'V FZ ∷ []', 'Pi (parameter-type parameter)',
                     'HasType Σ Γ body (branch-goal n constructor motive)'):
            self.assertIn(text, s)

    def test_branches_produce_actual_hastype_witness(self):
        s = source('Checkers/DependentBranches.mon')
        self.assertIn('Done proof ← check-proof', s)
        self.assertIn('Right (CheckedBranch body proof)', s)
        self.assertIn('CheckedBranchTelescope', s)

    def test_computed_return_uses_dependent_constructor_arguments(self):
        s = source('Checkers/ConstructorElaboration.mon')
        self.assertIn('check-constructor-arguments fuel Σ n Γ constructor arguments', s)
        self.assertIn('family-application family target', s)
        self.assertIn('IndexedRequest id arguments target applied', s)

    def test_elimination_premises_remain_proof_relevant(self):
        s = source('Rules/InductiveTyping.mon')
        self.assertIn('IndexedConstructorFormation', s)
        self.assertIn('IndexedCaseObligation', s)
        self.assertIn('HasType Σ Γ scrutinee scrutineeType', s)

    def test_agda_candidate_uses_safe_not_holes(self):
        s = (CORE / 'proofs/Cycle71/IndexedCoverage.agda').read_text()
        self.assertIn('OPTIONS --safe --without-K', s)
        self.assertIn('coverage-preserves-membership', s)
        self.assertIn('apart-irreflexive', s)
        self.assertNotRegex(s, r'\b(?:postulate|primTrustMe|TERMINATING)\b')
        self.assertNotIn('{!!}', s)

    def test_required_scripts_and_followup_are_present(self):
        self.assertTrue((CORE / 'tests/run_cycle71_monadc.sh').is_file())
        self.assertTrue((CORE / 'docs/Cycle71-Indexed-Inductive-Integration.org').is_file())


class ConservativeFiniteOracle(unittest.TestCase):
    def test_unknown_constructors_cannot_witness_absurdity(self):
        for i in range(80):
            self.assertFalse(rigid_clash(Index(i), Index(i+1), None))

    def test_only_distinct_members_of_same_trusted_inventory_clash(self):
        for left, right in itertools.product(range(10), repeat=2):
            permitted = frozenset(range(10))
            self.assertEqual(rigid_clash(Index(left), Index(right), permitted),
                             left != right)
            self.assertFalse(rigid_clash(Index(left), Index(right+100), permitted))

    def test_same_constructor_with_different_arguments_not_disjoint(self):
        known = frozenset([1, 2, 3])
        self.assertFalse(rigid_clash(Index(1, (Index(2),)),
                                     Index(1, (Index(3),)), known))

    def test_unresolved_pattern_omission_rejected(self):
        for n in range(1, 12):
            expected = tuple(range(n))
            obs = {c: (Index(None), Index(None)) for c in expected}
            self.assertFalse(finite_coverage(expected, expected[:-1], obs))
            self.assertTrue(finite_coverage(expected, expected, obs))

    def test_proved_clash_permits_single_omission(self):
        expected = (10, 20, 30)
        obs = {10:(Index(1), Index(2)), 20:(Index(1),Index(1)),
               30:(Index(2),Index(2))}
        self.assertTrue(finite_coverage(expected, (20,30), obs, frozenset([1,2])))
        self.assertFalse(finite_coverage(expected, (20,30), obs))
        self.assertFalse(finite_coverage(expected, (10,30), obs, frozenset([1,2])))

    def test_no_forged_missing_observations(self):
        self.assertFalse(finite_coverage((1,2), (1,),
                         {1:(Index(0), Index(1))}, frozenset([0,1])))

    def test_reject_duplicate_members_branches_and_aliens(self):
        for keys, arms, obs in [
            ((1,1), (1,), {1:(Index(1),Index(1))}),
            ((1,2), (1,1), {1:(Index(1),Index(1)),2:(Index(2),Index(2))}),
            ((1,2), (1,3), {1:(Index(1),Index(1)),2:(Index(2),Index(2))}),
        ]:
            self.assertFalse(finite_coverage(keys, arms, obs))

    def test_permutation_invariance(self):
        expected = (5, 8, 11, 14)
        obs = {i:(Index(None),Index(None)) for i in expected}
        for perm in itertools.permutations(expected):
            self.assertTrue(finite_coverage(expected, perm, obs))

    def test_deterministic_random_coverage_is_fail_closed(self):
        rng = random.Random(71)
        for _ in range(600):
            n = rng.randint(0, 12)
            ids = tuple(range(n))
            chosen = tuple(c for c in ids if rng.randint(0,1) == 0)
            obs = {c:(Index(None),Index(None)) for c in ids}
            self.assertEqual(finite_coverage(ids, chosen, obs), len(chosen)==n)


if __name__ == '__main__':
    unittest.main()
