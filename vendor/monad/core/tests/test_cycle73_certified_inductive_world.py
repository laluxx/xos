"""Cycle 73: source contracts plus independent finite admission oracle.

WARNING: Python's model is NOT the implementation and does not typecheck
Monad source. Native monadc acceptance is a separate, fail-closed gate.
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


def source(name: str) -> str:
    return (PORT / name).read_text(encoding='utf-8')


@dataclass(frozen=True)
class Constructor:
    ident: int
    fields: tuple[object, ...]
    target: int


@dataclass(frozen=True)
class Family:
    ident: int
    module_ident: int
    constructors: tuple[Constructor, ...]
    parameters: int = 0

    @property
    def keys(self):
        return (self.ident, self.module_ident) + tuple(c.ident for c in self.constructors)


@dataclass(frozen=True)
class World:
    global_ids: frozenset[int]
    families: tuple[Family, ...] = ()

    @property
    def occupied(self):
        return self.global_ids | frozenset(
            key for family in self.families for key in family.keys
        )


class Rejected(Exception):
    pass


def certify(world: World, family: Family) -> World:
    if family.parameters:
        raise Rejected('parameters')
    if len(family.keys) != len(set(family.keys)):
        raise Rejected('intra-family-key-collision')
    if world.occupied.intersection(family.keys):
        raise Rejected('cross-family-key-collision')
    for c in family.constructors:
        if c.target != family.ident:
            raise Rejected('wrong-return-family')
        for field in c.fields:
            if field not in ('Unit', family.ident):
                raise Rejected('unsupported-or-negative-field')
    return World(world.global_ids, world.families + (family,))


def certify_batch(world, batch):
    result = world
    for f in batch:
        result = certify(result, f)
    return result


def evaluate_constructor(world, family_id, constructor_id, arguments):
    matching = [family for family in world.families if family.ident == family_id]
    if len(matching) != 1:
        raise Rejected('unknown-family')
    family = matching[0]
    matches = [c for c in family.constructors if c.ident == constructor_id]
    if len(matches) != 1:
        raise Rejected('unknown-constructor')
    ctor = matches[0]
    if len(ctor.fields) != len(arguments):
        raise Rejected('arity')
    for kind, value in zip(ctor.fields, arguments):
        if kind == family_id:
            if value[0] != family_id:
                raise Rejected('foreign-recursive-child')
            evaluate_constructor(world, *value)
        elif kind == 'Unit' and value != 'tt':
            raise Rejected('wrong-ordinary-field')
    return (family_id, constructor_id, tuple(arguments))


class SourceRequirements(unittest.TestCase):
    modules = (
        'Rules/InductiveFormation.mon',
        'Syntax/InductiveSignature.mon',
        'Checkers/InductiveAdmission.mon',
        'Checkers/CertifiedConstructors.mon',
        'Checkers/CertifiedAutomaticSyntax.mon',
    )

    def test_substantial_monad_implementation(self):
        self.assertGreater(sum(source(n).count('\n') for n in self.modules), 700)
        for name in self.modules:
            with self.subTest(file=name):
                text = source(name)
                self.assertGreater(len(text.splitlines()), 115)
                self.assertIn(';;; Code:', text)
                self.assertNotRegex(text, r'(?m)^\s*(?:postulate|axiom|unsafeCoerce)\b')

    def test_no_second_term_language(self):
        for name in self.modules:
            self.assertNotRegex(source(name), r'(?m)^\s*data\s+(?:Term|SCExpr)\b')
            self.assertIn('import Syntax.Agda.Core.Syntax.', source(name))

    def test_constructor_formation_premises(self):
        data = source(self.modules[0])
        for phrase in ('RegularField', 'RecursiveField', 'NoSelf family A',
                       'HasType Σ Γ A (U ℓ)', 'ReturnFormation', 'FormTake',
                       'check-field-formation', 'sort-proof',
                       'check-constructor-formations', 'UnsupportedIndices',
                       'IndexTelescope', 'substitute-indices',
                       'UnsupportedFieldQuantity', 'parameter-quantity parameter'):
            with self.subTest(phrase=phrase):
                self.assertIn(phrase, data)

    def test_nominal_keys_include_module_and_constructor(self):
        data = source(self.modules[1])
        self.assertIn('id ∷ mid ∷ constructor-keys constructors', data)
        self.assertIn('FreshOrdinary', data)
        self.assertIn('ClosedLevel level', data)
        self.assertIn('UniqueKeys', data)
        self.assertIn('DisjointKeys', data)
        self.assertIn('fresh-checked', data)

    def test_registry_is_witness_indexed(self):
        data = source(self.modules[1])
        for name in ('CertifiedInductive', 'InductiveWorld',
                     'InductiveMember', 'LocatedFamily',
                     'lookup-family', 'world-signature', 'CertifiedClosed'):
            self.assertIn(name, data)
        self.assertIn('CheckedSignature Σ', data)

    def test_atomic_batch_and_no_partial_commit(self):
        data = source(self.modules[2])
        self.assertIn('certify-closed', data)
        self.assertIn('closed-evidence level', data)
        self.assertIn('OpenOrUnsolvedUniverse', data)
        self.assertIn('admit-batch', data)
        self.assertIn('admit-into', data)
        self.assertIn('WorldAdd world family certificate independent', data)
        self.assertIn('Left (CollidesWithInductive', data)

    def test_constructive_recursive_child_check(self):
        data = source(self.modules[3])
        for phrase in ('check-closed-call', 'check-field-value',
                       'check-arguments', 'find-formed', 'WrongRecursiveTree',
                       'check-proof fuel', 'same-scoped expected (Global family)',
                       'Con child arguments'):
            self.assertIn(phrase, data)

    def test_checked_grammar_not_authority_by_itself(self):
        data = source(self.modules[4])
        for phrase in ('CertifiedGrammar', 'CertifiedLiteralRequest',
                       'certified-grammar', 'projection-grammar',
                       'lookup-family world', 'check-closed-call',
                       'checked-case-layout', 'NotComplete'):
            self.assertIn(phrase, data)
        self.assertNotRegex(data, r'(?m)^\s*TyConstructor\s*:')

    def test_old_implementations_connected(self):
        adt = source('Checkers/AutomaticDeclarations.mon')
        lit = source('Modules/FirstClass.mon')
        self.assertIn('admit-source-declaration', adt)
        self.assertIn('admit-source-batch', adt)
        self.assertIn('certify-data-literal', lit)
        self.assertIn('certified-literal-grammar', lit)
        self.assertIn('projection-grammar (certified-grammar world)', lit)

    def test_no_claim_to_inductive_kernel_theorem(self):
        source_text = source('Syntax/IndexConstraints.mon')
        self.assertRegex(source_text,
                         r'data CheckedDisjointness\s*:: FamilyInventory n → Set\s*\n')
        self.assertNotRegex(source(self.modules[1]), r'(?m)^\s*TyCase\b')

    def test_native_acceptance_fixtures_exist(self):
        fixture = (CORE/'tests/fixtures/Cycle73-Closed-Inductives.mon').read_text()
        invalid = (CORE/'tests/fixtures/Cycle73-Rejected-Inductives.mon').read_text()
        self.assertIn('data ℕ : Set where', fixture)
        self.assertIn('suc (suc (suc zero))', fixture)
        self.assertIn('{{@0 globals : Globals}}', fixture)
        self.assertIn('Bad → Bad', invalid)

    def test_doc_and_proof_candidate(self):
        doc = (CORE/'docs/Cycle73-Inductive-Signature-Admission.org').read_text()
        self.assertIn('Cycle 74', doc)
        self.assertIn('unsupported', doc.lower())
        agda = (CORE/'proofs/Cycle73/InductiveKeySeparation.agda').read_text()
        self.assertIn('disjointTail', agda)
        self.assertNotRegex(agda, r'(?m)^\s*(?:postulate|{-#\s*TERMINATING)')


class IndependentFiniteOracle(unittest.TestCase):
    def setUp(self):
        self.base = World(frozenset({1, 2, 3}))
        self.booleans = Family(10, 11, (Constructor(12, (), 10), Constructor(13, (), 10)))
        self.nats = Family(20, 21, (Constructor(22, (), 20), Constructor(23, (20,), 20)))

    def test_two_unrelated_families(self):
        world = certify_batch(self.base, (self.booleans, self.nats))
        self.assertEqual(len(world.families), 2)
        self.assertEqual(len(world.occupied), 11)

    def test_nullary_and_recursive_nat_values(self):
        world = certify(self.base, self.nats)
        z = evaluate_constructor(world, 20, 22, ())
        for _ in range(20):
            z = evaluate_constructor(world, 20, 23, (z,))
        self.assertEqual(z[0:2], (20, 23))

    def test_key_collision_inside_family(self):
        for field in ('family', 'module'):
            ctor = 10 if field == 'family' else 11
            with self.subTest(field=field), self.assertRaises(Rejected):
                certify(self.base, Family(10, 11, (Constructor(ctor, (), 10),)))

    def test_global_collision(self):
        with self.assertRaises(Rejected):
            certify(self.base, Family(10, 1, (Constructor(12, (), 10),)))

    def test_cross_family_constructor_collision(self):
        world = certify(self.base, self.booleans)
        with self.assertRaises(Rejected):
            certify(world, Family(20, 21, (Constructor(12, (), 20),)))

    def test_constructor_return_wrong_head(self):
        with self.assertRaises(Rejected):
            certify(self.base, Family(10, 11, (Constructor(12, (), 100),)))

    def test_negative_and_unknown_occurrences_rejected(self):
        for bad in ('Pi', 'F→F', 42, ('nested', 10)):
            with self.subTest(bad=bad), self.assertRaises(Rejected):
                certify(self.base, Family(10, 11, (Constructor(12, (bad,), 10),)))

    def test_parameterized_family_is_not_silently_admitted(self):
        with self.assertRaises(Rejected):
            certify(self.base, Family(10, 11, (), parameters=1))

    def test_rejection_preserves_original_world(self):
        snapshot = self.base
        with self.assertRaises(Rejected):
            certify_batch(snapshot, (self.booleans,
                           Family(20, 21, (Constructor(12, (), 20),))))
        self.assertEqual(snapshot, self.base)
        self.assertEqual(snapshot.families, ())

    def test_recursive_child_must_belong_to_owner(self):
        world = certify_batch(self.base, (self.booleans, self.nats))
        foreign = evaluate_constructor(world, 10, 12, ())
        with self.assertRaises(Rejected):
            evaluate_constructor(world, 20, 23, (foreign,))

    def test_wrong_arity_and_wrong_owner(self):
        world = certify(self.base, self.nats)
        for args in ((), (1, 2)):
            with self.assertRaises(Rejected):
                evaluate_constructor(world, 20, 23, args)
        with self.assertRaises(Rejected):
            evaluate_constructor(world, 10, 22, ())

    def test_no_spontaneous_global_registration(self):
        world = certify(self.base, self.booleans)
        self.assertEqual(world.global_ids, self.base.global_ids)
        self.assertFalse(12 in world.global_ids)

    def test_deterministic_finite_collision_matrix(self):
        rng = random.Random(73)
        for i in range(1600):
            a, b, c = (rng.randrange(0, 80) for _ in range(3))
            family = Family(a, b, (Constructor(c, (), a),))
            expected = len({a, b, c}) == 3 and not ({a, b, c} & self.base.global_ids)
            try:
                result = certify(self.base, family)
            except Rejected:
                self.assertFalse(expected, (i, family))
            else:
                self.assertTrue(expected, (i, family))
                self.assertEqual(result.families[-1], family)


if __name__ == '__main__':
    unittest.main()
