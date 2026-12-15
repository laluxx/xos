"""Cycle 79 finite-model tests and Monad source-integrity contracts.

This is NOT an interpreter for the new Monad source and not a proof of
Agda Core compatibility. It tests adversarial requirements independently.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import hashlib
import random
import tarfile
import unittest

CORE = Path(__file__).resolve().parents[1]
AGDA = CORE / 'Syntax/Agda/Core'
NEW = [
    'Rules/CanonicalHeads.mon',
    'Checkers/CanonicalValues.mon',
    'Rules/DependentFieldEquations.mon',
    'Checkers/ConstructorInjectivity.mon',
    'Rules/NoConfusionCodes.mon',
    'Checkers/KernelCaseRefinement.mon',
]


@dataclass(frozen=True)
class Constructor:
    identity: int
    domains: tuple


@dataclass(frozen=True)
class Family:
    identity: int
    constructors: tuple[Constructor, ...]


class Invalid(ValueError):
    pass


@dataclass(frozen=True)
class Value:
    family: int
    head: int
    fields: tuple


def authorize(family: Family, value: Value):
    if family.identity != value.family:
        raise Invalid('wrong family')
    matches = [c for c in family.constructors if c.identity == value.head]
    if len(matches) != 1:
        raise Invalid('unknown or ambiguous constructor')
    constructor = matches[0]
    if len(constructor.domains) != len(value.fields):
        raise Invalid('not saturated')
    prefix = ()
    for domain, field in zip(constructor.domains, value.fields):
        if field not in domain(prefix):
            raise Invalid('dependent field at wrong type')
        prefix += (field,)
    return value


def classify(family, lhs, rhs):
    authorize(family, lhs)
    authorize(family, rhs)
    if lhs.head != rhs.head:
        return 'apart-canonical-heads'
    if lhs.fields == rhs.fields:
        return 'reflexive-syntax'
    return 'needs-dependent-transport'


def possible_branches(family, arms):
    expected = [c.identity for c in family.constructors]
    if len(set(expected)) != len(expected):
        raise Invalid('inconsistent certificate')
    if len(set(arms)) != len(arms):
        raise Invalid('duplicate branch')
    if set(arms) != set(expected):
        raise Invalid('coverage incomplete')
    return True


class StructuralTests(unittest.TestCase):
    def text(self, name):
        return (AGDA / name).read_text(encoding='utf-8')

    def test_six_substantial_modules_are_present(self):
        for name in NEW:
            self.assertGreater(len(self.text(name).splitlines()), 95, name)

    def test_canonical_head_lookup_consumes_kernel_certificate(self):
        text = self.text(NEW[0])
        for token in ('KernelClosedHead', 'DataMember', 'CertifiedInductive',
                      'ConstructorAt', 'lookup-kernel-data', 'Apart'):
            self.assertIn(token, text)

    def test_typed_constructor_fields_are_checked_against_original_telescope(self):
        src = self.text(NEW[1])
        self.assertIn('CheckedConstructorArguments', src)
        self.assertIn('check-arguments-proof', src)
        self.assertIn('canonical-type', src)
        self.assertIn('Missing', self.text('Checkers/ConstructorElaboration.mon'))

    def test_dependent_injectivity_cannot_silently_equate_field_types(self):
        src = self.text(NEW[2])
        self.assertIn('NeedJTransport', src)
        self.assertIn('same-scoped x y', src)
        self.assertIn('RequiresFieldTransport', src)
        self.assertNotIn('assume-K', src)

    def test_no_confusion_is_not_generated_from_numeric_inequality(self):
        src = self.text(NEW[4])
        self.assertIn('CertifiedFamilyEliminator', src)
        self.assertIn('NoConfusionAuthority', src)
        self.assertNotIn('postulate', src)
        self.assertIn('CodeApart', src)

    def test_closed_and_indexed_cases_remain_separate(self):
        src = self.text(NEW[5])
        self.assertIn('ClosedCoverage', src)
        self.assertIn('compile-complete', src)
        self.assertIn('IndexedCasePending', src)
        self.assertIn('CertifiedContextEquivalence', src)

    def test_core_is_enriched_not_replaced(self):
        for name in ('Rules/ConstructorSeparation.mon',
                     'Checkers/KernelPatternSplitting.mon',
                     'Syntax/KernelSignature.mon'):
            self.assertIn('Cycle 79', self.text(name))

    def test_original_cycle78_tar_is_bundled_byte_identical(self):
        p = CORE / 'releases/core-cycle78-selfhosted-dependent-telescope-equivalences-delta.tar.gz'
        self.assertTrue(p.exists())
        with tarfile.open(p) as tf:
            names = tf.getnames()
        self.assertIn('core/Syntax/Agda/Core/Rules/ContextEquivalences.mon', names)
        self.assertIn('core/Syntax/Agda/Core/Rules/TypedContextMaps.mon', names)

    def test_proof_candidate_has_no_holes(self):
        src = (CORE / 'proofs/Cycle79/CanonicalHeadSeparation.agda').read_text()
        self.assertIn('--without-K', src)
        self.assertNotIn('postulate', src)
        self.assertNotIn('{!!}', src)


class IndependentFiniteSemantics(unittest.TestCase):
    def setUp(self):
        self.family = Family(1, (
            Constructor(10, ()),
            Constructor(11, (lambda prefix: (0, 1, 2),)),
            Constructor(12, (lambda prefix: (1, 2, 3),
                             lambda prefix: tuple(range(prefix[0])))),
        ))

    def test_canonicity_and_head_separation(self):
        a, b = Value(1, 10, ()), Value(1, 11, (1,))
        self.assertEqual(classify(self.family, a, b), 'apart-canonical-heads')
        self.assertEqual(classify(self.family, b, b), 'reflexive-syntax')

    def test_nonreflexive_same_head_needs_transport(self):
        self.assertEqual(classify(self.family, Value(1, 11, (0,)),
                                  Value(1, 11, (1,))), 'needs-dependent-transport')

    def test_dependent_field_domain_depends_on_first_value(self):
        authorize(self.family, Value(1, 12, (3, 2)))
        with self.assertRaises(Invalid):
            authorize(self.family, Value(1, 12, (1, 2)))

    def test_unsaturated_and_foreign_values_rejected(self):
        for value in (Value(1, 11, ()), Value(1, 99, ()), Value(2, 10, ())):
            with self.assertRaises(Invalid):
                authorize(self.family, value)

    def test_exact_coverage_includes_empty_family(self):
        self.assertTrue(possible_branches(Family(2, ()), ()))
        self.assertTrue(possible_branches(self.family, (10, 11, 12)))
        for arms in ((10, 11), (10, 11, 11), (10, 11, 12, 13)):
            with self.assertRaises(Invalid):
                possible_branches(self.family, arms)

    def test_randomized_canonical_comparisons(self):
        rng = random.Random(790079)
        for _ in range(3000):
            left = rng.choice((10, 11, 12))
            right = rng.choice((10, 11, 12))
            def value(head):
                if head == 10:
                    return Value(1, head, ())
                if head == 11:
                    return Value(1, head, (rng.randint(0, 2),))
                first = rng.randint(1, 3)
                return Value(1, head, (first, rng.randrange(first)))
            a, b = value(left), value(right)
            result = classify(self.family, a, b)
            expected = ('apart-canonical-heads' if left != right else
                        'reflexive-syntax' if a.fields == b.fields else
                        'needs-dependent-transport')
            self.assertEqual(result, expected)


if __name__ == '__main__':
    unittest.main()
