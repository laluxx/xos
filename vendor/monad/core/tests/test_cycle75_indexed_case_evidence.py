"""Cycle 75: source contracts and independent finite indexed-case oracle.

The oracle is a deliberately SMALL independent Nat/Vec model, not execution
of the new Monad code and not a replacement for a kernel proof or monadc.
"""
from __future__ import annotations
from dataclasses import dataclass
from pathlib import Path
import itertools
import random
import re
import unittest

CORE = Path(__file__).resolve().parents[1]
PORT = CORE / 'Syntax' / 'Agda' / 'Core'
NEW = (
    'Rules/CheckedIndexEquations.mon',
    'Rules/IndexedIntroductions.mon',
    'Rules/DependentCaseTyping.mon',
    'Reduce/CertifiedIota.mon',
    'Checkers/IndexedCaseAdmission.mon',
)

def read(name):
    return (PORT / name).read_text(encoding='utf-8')

@dataclass(frozen=True)
class Index:
    head: str
    arguments: tuple['Index', ...] = ()

def index_nat(n):
    x = Index('zero')
    for _ in range(n):
        x = Index('suc', (x,))
    return x

@dataclass(frozen=True)
class Constructor:
    ident: int
    field_types: tuple[str, ...]
    index: Index

@dataclass(frozen=True)
class Family:
    ident: int
    constructors: tuple[Constructor, ...]
    admitted: bool

class Reject(Exception):
    pass

def rigid_clash(x, y, *, disjointness):
    if x == y:
        return False
    if not disjointness or x.head not in disjointness or y.head not in disjointness:
        return False
    if x.head != y.head:
        return True
    return len(x.arguments) == len(y.arguments) and any(
        rigid_clash(a, b, disjointness=disjointness)
        for a, b in zip(x.arguments, y.arguments)
    )

def equation_status(left, right, *, disjointness=frozenset()):
    if left == right:
        return 'solved'
    if rigid_clash(left, right, disjointness=disjointness):
        return 'contradiction'
    return 'blocked'

def constructed_type(family, ident, arguments):
    if not family.admitted:
        raise Reject('family not admitted')
    matches = [c for c in family.constructors if c.ident == ident]
    if len(matches) != 1:
        raise Reject('missing or ambiguous constructor')
    ctor = matches[0]
    if len(arguments) != len(ctor.field_types):
        raise Reject('wrong arity')
    for expected, term in zip(ctor.field_types, arguments):
        if expected == 'Nat' and not isinstance(term, int):
            raise Reject('bad field')
    return ctor.index

def checked_cases(family, alternatives):
    if not family.admitted:
        raise Reject('raw family')
    ids = [c.ident for c in family.constructors]
    if len(ids) != len(set(ids)):
        raise Reject('duplicate inventory')
    keys = [key for key, _ in alternatives]
    if len(keys) != len(set(keys)):
        raise Reject('duplicate alternatives')
    if set(keys) != set(ids):
        raise Reject('missing/foreign branch')
    return dict(alternatives)

def execute_case(family, arms, constructor_id, args):
    type_ = constructed_type(family, constructor_id, args)
    checked = checked_cases(family, arms)
    return checked[constructor_id](*args), type_

class MonadSourceContracts(unittest.TestCase):
    def test_substantial_existing_core_enrichment(self):
        self.assertGreaterEqual(sum(len(read(x).splitlines()) for x in NEW), 725)
        for name in NEW:
            with self.subTest(name=name):
                s = read(name)
                self.assertIn(';;; Code:', s)
                self.assertGreater(len(s.splitlines()), 80)
                self.assertIn('module Syntax.Agda.Core.', s)
                self.assertNotRegex(s, r'(?m)^\s*(?:postulate|unsafeCoerce|axiom)\b')
                self.assertNotIn('data SCExpr ::', s)
                self.assertNotIn('data Term ::', s)

    def test_typed_equations_are_not_booleans(self):
        s = read(NEW[0])
        for part in ('WellTypedEquation', 'HasType Σ Γ lhs A', 'HasType Σ Γ rhs A',
                     'check-proof fuel checked', 'SolvedReflexively', 'RefutedByHead',
                     'BlockedByIndices', 'EquationTelescope', 'reflexive-system'):
            self.assertIn(part, s)
        self.assertIn('Left CannotDeleteBlocked', s)

    def test_constructor_computes_result_from_args(self):
        s = read(NEW[1])
        for part in ('InventoryConstructor', 'find-in-formed-inventory',
                     'CheckedConstructorArguments', 'CheckedIndexedResult',
                     'check-arguments-proof', 'check-index-arguments fuel checked',
                     'same-scoped result (apply-spine', 'IndexedResultProof'):
            self.assertIn(part, s)
        self.assertNotIn('AdmitConstructor', s)

    def test_dependent_case_preserves_motive_and_identity(self):
        s = read(NEW[2])
        for part in ('CheckedMotive', 'ValidMotive : HasType',
                     'BranchInInventory', 'CheckedBranchTelescope',
                     'check-exact-branches', 'FullDependentCase',
                     'case-type n s P = instantiate n P s'):
            self.assertIn(part, s)

    def test_iota_endpoints_not_unconstrained(self):
        s = read(NEW[3])
        for part in ('IotaComputation', 'IotaFromCheckedBranch',
                     'BranchInInventory', 'checked-alternatives arms',
                     'apply-constructor-branch', 'SomeIota', 'CertifiedIota'):
            self.assertIn(part, s)
        self.assertNotIn('Converts Σ Γ source target', s.split(';;; II.')[0])
        self.assertNotIn('postulate', s)

    def test_exact_inventory_precedes_case_compilation(self):
        s = read(NEW[4])
        for part in ('IndexedConstructorInventory', 'check-formed-arm-identifiers',
                     'compile-complete (formed-ids forms)', 'check-exact-branches',
                     'TypedExactCase', 'compile-typed-indexed-case'):
            self.assertIn(part, s)
        self.assertNotIn('AssumeImpossible', s)

    def test_prior_modules_are_genuinely_extended(self):
        self.assertIn('classify-typed-obligations', read('Checkers/IndexedCoverage.mon'))
        self.assertIn('CaseWithFormedInventory', read('Rules/InductiveTyping.mon'))
        self.assertIn('checked-iota-target', read('Reduce/CertifiedIota.mon'))
        self.assertNotIn('import Syntax.Agda.Core.Reduce.CertifiedIota', read('Reduce/ConstructorCase.mon'))

    def test_upstream_trace_and_handoff_exist(self):
        doc = (CORE / 'docs/Cycle75-Indexed-Constructor-Case-Integration.org').read_text()
        for p in ('Agda.Core.Rules.Typing', 'Agda.Core.Checkers.TypeCheck',
                  'Cycle 76', 'native', 'blocked', 'subject reduction'):
            self.assertIn(p, doc)
        proof = (CORE / 'proofs/Cycle75/CaseIndexPreservation.agda').read_text()
        for part in ('--safe', '--without-K', 'map-membership', 'preserve-id'):
            self.assertIn(part, proof)
        self.assertNotRegex(proof, r'(?m)^\s*(?:postulate|\{!!\}|\?)\s*$')

    def test_fail_closed_native_runner(self):
        sh = (CORE / 'tests/run_cycle75_monadc.sh').read_text()
        self.assertIn('command -v monadc', sh)
        self.assertIn('exit 2', sh)

class FiniteIndexedCaseOracle(unittest.TestCase):
    def setUp(self):
        self.vec = Family(100, (Constructor(102, (), index_nat(0)),
                                Constructor(103, ('Nat',), index_nat(1))), True)

    def test_equality_is_reflexive(self):
        for n in range(50):
            self.assertEqual(equation_status(index_nat(n), index_nat(n)), 'solved')

    def test_untrusted_head_differences_are_blocked(self):
        for n in range(12):
            self.assertEqual(equation_status(index_nat(n), index_nat(n+1)), 'blocked')

    def test_disjointness_is_explicit(self):
        self.assertEqual(equation_status(Index('zero'), Index('suc', (Index('zero'),)),
                          disjointness={'zero', 'suc'}), 'contradiction')

    def test_same_head_different_index_is_not_clash_without_recursion(self):
        x, y = Index('suc', (Index('unknown'),)), Index('suc', (Index('zero'),))
        self.assertEqual(equation_status(x, y, disjointness={'zero', 'suc'}), 'blocked')

    def test_no_constructor_without_formal_admission(self):
        bad = Family(100, self.vec.constructors, False)
        with self.assertRaises(Reject):
            constructed_type(bad, 102, ())

    def test_no_forged_constructor_ids(self):
        with self.assertRaises(Reject):
            constructed_type(self.vec, 9999, ())

    def test_constructor_result_is_not_supplied_by_caller(self):
        self.assertEqual(constructed_type(self.vec, 103, (7,)), index_nat(1))

    def test_wrong_field_arity_rejected(self):
        for c, args in ((102, (2,)), (103, ()), (103, (1, 2))):
            with self.subTest(c=c, args=args), self.assertRaises(Reject):
                constructed_type(self.vec, c, args)

    def test_wrong_field_type_rejected(self):
        with self.assertRaises(Reject):
            constructed_type(self.vec, 103, ('fake',))

    def test_complete_branches(self):
        branches = ((102, lambda: 0), (103, lambda x: x+1))
        self.assertEqual(execute_case(self.vec, branches, 102, ()), (0, index_nat(0)))
        self.assertEqual(execute_case(self.vec, branches, 103, (5,)), (6, index_nat(1)))

    def test_absent_branch_not_inferred_impossible(self):
        with self.assertRaises(Reject):
            checked_cases(self.vec, ((103, lambda x: x),))

    def test_unknown_arm_rejected(self):
        with self.assertRaises(Reject):
            checked_cases(self.vec, ((102, lambda: 0), (103, lambda x: x), (104, lambda: 3)))

    def test_repeated_arm_rejected(self):
        with self.assertRaises(Reject):
            checked_cases(self.vec, ((102, lambda: 0), (102, lambda: 0), (103, lambda x: x)))

    def test_duplicate_constructor_inventory_rejected(self):
        family = Family(100, self.vec.constructors + (self.vec.constructors[0],), True)
        with self.assertRaises(Reject):
            checked_cases(family, ((102, lambda: 0), (103, lambda x: x)))

    def test_branch_permutation_preserves_dispatch(self):
        arms = ((103, lambda x: x+4), (102, lambda: 9))
        self.assertEqual(execute_case(self.vec, arms, 102, ()), (9, index_nat(0)))

    def test_1000_random_fail_closed_patterns(self):
        rng = random.Random(75)
        for _ in range(1000):
            a = index_nat(rng.randrange(12))
            b = index_nat(rng.randrange(12))
            status = equation_status(a, b)
            self.assertEqual(status == 'solved', a == b)
            self.assertNotEqual(status, 'contradiction')

    def test_constructor_owner_collision_matrix(self):
        for x, y in itertools.product(range(12), range(12)):
            family = Family(1, (Constructor(x, (), index_nat(0)),
                                Constructor(y, (), index_nat(0))), True)
            arms = ((x, lambda: 0), (y, lambda: 1))
            if x == y:
                with self.assertRaises(Reject):
                    checked_cases(family, arms)
            else:
                self.assertEqual(set(checked_cases(family, arms)), {x, y})

if __name__ == '__main__':
    unittest.main()
