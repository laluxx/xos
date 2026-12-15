"""Cycle 80: source contracts and independent finite-case model.

These tests DO NOT execute Monad; they test the source-level trust boundary
and an independently defined finite semantics. The native gate stays blocked.
"""
from __future__ import annotations
import random
import unittest
from dataclasses import dataclass
from pathlib import Path

CORE = Path(__file__).resolve().parents[1]
MON = CORE / 'Syntax/Agda/Core'

NEW = (
    'Rules/ClosedCaseElimination.mon',
    'Rules/KernelCaseTyping.mon',
    'Reduce/KernelIota.mon',
    'Rules/CaseSpineFusion.mon',
    'Checkers/EliminationAdmission.mon',
    'Rules/NoConfusionElimination.mon',
)

@dataclass(frozen=True)
class Constructor:
    id: int
    fields: int

@dataclass(frozen=True)
class Family:
    id: int
    constructors: tuple[Constructor, ...]

@dataclass(frozen=True)
class Canonical:
    head: int
    fields: tuple[int, ...]

class Rejected(Exception):
    pass

def check_finite_family(f: Family):
    if len({c.id for c in f.constructors}) != len(f.constructors):
        raise Rejected('duplicate kernel constructor ID')
    if f.id in {c.id for c in f.constructors}:
        raise Rejected('nominal collision with family')
    if any(c.fields < 0 for c in f.constructors):
        raise Rejected('invalid telescope')
    return f

def check_finite_case(f: Family, arms: dict[int, callable]):
    check_finite_family(f)
    expected = {c.id for c in f.constructors}
    if set(arms) != expected:
        raise Rejected('incomplete or foreign case')
    return f, arms

def apply_case(checked, value: Canonical):
    family, arms = checked
    found = [c for c in family.constructors if c.id == value.head]
    if len(found) != 1 or len(value.fields) != found[0].fields:
        raise Rejected('not a saturated member of family')
    return arms[value.head](*value.fields)

def plan_no_confusion(f: Family, a: Canonical, b: Canonical):
    check_finite_family(f)
    for value in (a, b):
        head = next((c for c in f.constructors if c.id == value.head), None)
        if head is None or len(value.fields) != head.fields:
            raise Rejected('uncertified canonical value')
    return 'needs-J-code-proof' if a.head != b.head else 'needs-dependent-field-transport'

class SourceContracts(unittest.TestCase):
    def read(self, path):
        return (MON / path).read_text(encoding='utf-8')

    def test_all_six_modules_are_substantive(self):
        for file in NEW:
            self.assertGreaterEqual(len(self.read(file).splitlines()), 95, file)

    def test_old_term_syntax_still_canonical(self):
        source = self.read('Rules/ClosedCaseElimination.mon')
        for token in ('DataMember', 'CertifiedInductive', 'KernelSignature',
                      'ClosedScrutineeEvidence', 'CheckedMotive',
                      'CheckedBranchTelescope', 'check-exact-branches',
                      'closed-case-type'):
            self.assertIn(token, source)
        self.assertNotIn('postulate', source)

    def test_constructor_executability_is_proof_indexed(self):
        src = self.read('Rules/KernelCaseTyping.mon')
        self.assertIn('KConstructor', src)
        self.assertIn('CanonicalValue', src)
        self.assertIn('KClosedCase', src)
        self.assertIn('ClosedEliminator', src)
        self.assertIn('check-kernel-case', src)

    def test_reduction_endpoints_not_caller_supplied(self):
        src = self.read('Reduce/KernelIota.mon')
        self.assertIn('lookup-typed-branch', src)
        self.assertIn('apply-constructor-branch', src)
        self.assertIn('KernelIotaTypePreservation', src)
        self.assertNotIn('trust-me', src)

    def test_motive_binder_is_lifted(self):
        src = self.read('Rules/CaseSpineFusion.mon')
        self.assertIn('lift-renaming', src)
        self.assertIn('lift-substitution', src)
        self.assertIn('substitute-case-branches', src)

    def test_source_batch_is_atomic(self):
        src = self.read('Checkers/EliminationAdmission.mon')
        self.assertIn('check-case-batch', src)
        self.assertIn('Left err → Left err', src)
        self.assertIn('KernelHasType', src)

    def test_no_confusion_needs_j_and_typechecking(self):
        src = self.read('Rules/NoConfusionElimination.mon')
        self.assertIn('ElimJ', src)
        self.assertIn('CheckedRefutation', src)
        self.assertIn('KernelHasType', src)
        self.assertNotIn('postulate', src)
        self.assertNotIn('unsafeCoerce', src)

    def test_older_no_confusion_rule_now_requires_refuter(self):
        src = self.read('Rules/NoConfusionCodes.mon')
        self.assertIn('BuiltFromAdmittedFamily', src)
        self.assertIn('KernelHasType kernel Γ refuter', src)

    def test_type_theory_proof_candidate_is_no_k(self):
        src = (CORE / 'proofs/Cycle80/FiniteNoConfusion.agda').read_text()
        self.assertIn('--without-K', src)
        self.assertIn('transport (Code on)', src)
        self.assertNotIn('postulate', src)
        self.assertNotIn('{!!}', src)

    def test_native_gate_cannot_claim_success_from_source(self):
        src = (CORE / 'tests/run_cycle80_monadc.sh').read_text()
        self.assertIn('exit 2', src)
        self.assertIn('BLOCKED:', src)

class FiniteModel(unittest.TestCase):
    def test_nullary_adts(self):
        f = Family(40, (Constructor(10, 0), Constructor(11, 0)))
        checked = check_finite_case(f, {10: lambda: 'left', 11: lambda: 'right'})
        self.assertEqual(apply_case(checked, Canonical(11, ())), 'right')
        self.assertEqual(plan_no_confusion(f, Canonical(10, ()), Canonical(11, ())),
                         'needs-J-code-proof')

    def test_recursive_constructor_is_saturated(self):
        f = Family(44, (Constructor(12, 0), Constructor(13, 1)))
        checked = check_finite_case(f, {12: lambda: 0, 13: lambda n: n + 1})
        self.assertEqual(apply_case(checked, Canonical(13, (8,))), 9)
        with self.assertRaises(Rejected):
            apply_case(checked, Canonical(13, ()))

    def test_empty_family_has_empty_inventory(self):
        check_finite_case(Family(1, ()), {})
        with self.assertRaises(Rejected):
            check_finite_case(Family(1, ()), {100: lambda: None})

    def test_duplicate_constructor_id_rejected(self):
        with self.assertRaises(Rejected):
            check_finite_family(Family(50, (Constructor(2, 0), Constructor(2, 1))))

    def test_family_id_collision_rejected(self):
        with self.assertRaises(Rejected):
            check_finite_family(Family(50, (Constructor(50, 0),)))

    def test_foreign_constructor_rejected(self):
        f = Family(50, (Constructor(2, 0),))
        with self.assertRaises(Rejected):
            apply_case(check_finite_case(f, {2: lambda: 5}), Canonical(3, ()))

    def test_case_missing_branch_fails(self):
        f = Family(50, (Constructor(2, 0), Constructor(3, 0)))
        with self.assertRaises(Rejected):
            check_finite_case(f, {2: lambda: 5})

    def test_case_extra_branch_fails(self):
        f = Family(50, (Constructor(2, 0),))
        with self.assertRaises(Rejected):
            check_finite_case(f, {2: lambda: 5, 3: lambda: 9})

    def test_randomized_case_semantics_and_refuter_obligations(self):
        rng = random.Random(80318)
        for _ in range(2400):
            n = rng.randrange(1, 8)
            family = Family(900, tuple(Constructor(100 + i, rng.randrange(0, 5))
                                       for i in range(n)))
            arms = {c.id: (lambda *fields, tag=c.id: (tag, tuple(fields)))
                    for c in family.constructors}
            checked = check_finite_case(family, arms)
            first, second = rng.choice(family.constructors), rng.choice(family.constructors)
            left = Canonical(first.id, tuple(rng.randrange(30) for _ in range(first.fields)))
            right = Canonical(second.id, tuple(rng.randrange(30) for _ in range(second.fields)))
            self.assertEqual(apply_case(checked, left), (left.head, left.fields))
            status = plan_no_confusion(family, left, right)
            if left.head != right.head:
                self.assertEqual(status, 'needs-J-code-proof')
            else:
                self.assertEqual(status, 'needs-dependent-field-transport')

if __name__ == '__main__':
    unittest.main()
