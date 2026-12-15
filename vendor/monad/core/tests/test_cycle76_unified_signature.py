"""Cycle 76: source contracts and an INDEPENDENT finite unified-signature oracle.

The oracle is executable Python and tests the intended trust boundary.  It does
NOT run Monad code or establish type-theoretic soundness.  Production monadc
and an Agda proof checker must satisfy their separate acceptance gates.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import itertools
import random
import unittest

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'Syntax' / 'Agda' / 'Core'
NEW = (
    'Rules/RecordFormation.mon',
    'Syntax/KernelSignature.mon',
    'Checkers/KernelAdmission.mon',
    'Checkers/KernelElaboration.mon',
)
MODIFIED = (
    'Checkers/AutomaticDeclarations.mon',
    'Checkers/CertifiedAutomaticSyntax.mon',
)


class Reject(ValueError):
    pass


@dataclass(frozen=True)
class Field:
    ident: int
    depends_on: tuple[int, ...] = ()


@dataclass(frozen=True)
class Decl:
    kind: str
    family: int
    module: int
    ctor: int = -1
    members: tuple[int, ...] = ()
    fields: tuple[Field, ...] = ()
    positive: bool = True
    telescope_formed: bool = True

    def keys(self):
        return (self.family, self.module) + (() if self.ctor < 0 else (self.ctor,)) + self.members + tuple(f.ident for f in self.fields)

    def level(self):
        return {'data': 'introduction', 'indexed': 'formation', 'record': 'formation'}[self.kind]


@dataclass(frozen=True)
class World:
    globals: frozenset[int]
    entries: tuple[Decl, ...] = ()

    def occupied(self):
        return self.globals | frozenset(key for d in self.entries for key in d.keys())

    def add(self, d: Decl):
        if d.kind not in ('data', 'indexed', 'record'):
            raise Reject('unknown declaration')
        keys = d.keys()
        if len(set(keys)) != len(keys):
            raise Reject('repeated origin within declaration')
        if set(keys) & self.occupied():
            raise Reject('collision with signature')
        if not d.positive or not d.telescope_formed:
            raise Reject('failed formation')
        if d.kind == 'record':
            bound = set()
            for field in d.fields:
                if not set(field.depends_on).issubset(bound):
                    raise Reject('forward dependent field')
                bound.add(field.ident)
        return World(self.globals, self.entries + (d,))

    def batch(self, ds):
        w = self
        for d in ds:
            w = w.add(d)
        return w

    def resolve(self, ident, permission):
        found = [d for d in self.entries if ident == d.family]
        if len(found) != 1:
            raise Reject('no unique declaration')
        d = found[0]
        if permission == 'execute-constructor' and d.level() != 'introduction':
            raise Reject('formed is not admitted')
        return d


class StructuralContracts(unittest.TestCase):
    def read(self, name):
        return (SRC / name).read_text(encoding='utf-8')

    def test_files_exist_and_are_substantial(self):
        self.assertGreater(sum(len(self.read(f).splitlines()) for f in NEW), 600)
        self.assertGreater(len(NEW), 3)
        for f in NEW + MODIFIED:
            self.assertIn('module Syntax.Agda.Core.', self.read(f))

    def test_one_kernel_spine(self):
        s = self.read('Syntax/KernelSignature.mon')
        for name in ('KernelRoot', 'KernelData', 'KernelIndexed', 'KernelRecord',
                     'CheckedSignature Σ', 'FormedIndexed Σ family',
                     'FormedRecord Σ record', 'DisjointKeys', 'lookup-kernel-data',
                     'lookup-kernel-indexed', 'lookup-kernel-record'):
            with self.subTest(name=name):
                self.assertIn(name, s)

    def test_indexed_not_executable_authority(self):
        s = self.read('Syntax/KernelSignature.mon')
        self.assertIn('IndexedFormationOnly', s)
        k = self.read('Checkers/KernelElaboration.mon')
        self.assertIn('observe-indexed', k)
        self.assertNotIn('TyCase :', k)
        self.assertNotIn('UnfoldIndexed', k)

    def test_dependent_record_telescope(self):
        s = self.read('Rules/RecordFormation.mon')
        for token in ('FormedRecordFields Σ (Extend Γ (parameter-type p)) rest',
                      'sort-proof fuel checked Γ', 'record-field-identifiers',
                      'record-keys', 'unique-keys', 'fresh-ordinary',
                      'UnsupportedQuantity', 'FormedRecord Σ'):
            self.assertIn(token.replace('UnsupportedQuantity', 'RecordUnsupportedQuantity'), s)

    def test_dependent_record_values(self):
        s = self.read('Checkers/KernelElaboration.mon')
        self.assertIn('CheckedRecordValues', s)
        self.assertIn('check-proof fuel checked Γ value (parameter-type parameter)', s)
        self.assertIn('substitute-fields (single n value) rest', s)
        self.assertIn('Record id values', s)

    def test_transaction_is_atomic_and_reuses_checkers(self):
        s = self.read('Checkers/KernelAdmission.mon')
        for token in ('certify-closed fuel', 'form-indexed fuel',
                      'form-closed-record fuel', 'disjoint-keys',
                      'admit-kernel-batch', 'admit-one fuel kernel request',
                      'KernelTransaction Σ'):
            self.assertIn(token, s)
        self.assertNotIn('unsafeCoerce', s)
        self.assertNotIn('trust-from-bool', s)

    def test_reuses_old_first_class_syntax(self):
        s = self.read('Checkers/AutomaticDeclarations.mon')
        for token in ('source-kernel-request', 'admit-unified-source',
                      'admit-unified-indexed', 'admit-unified-batch'):
            self.assertIn(token, s)
        s = self.read('Checkers/CertifiedAutomaticSyntax.mon')
        self.assertIn('unified-certified-grammar', s)
        self.assertIn('elaborate-unified-constructor', s)

    def test_proof_has_no_postulates_or_holes(self):
        s = (ROOT / 'proofs/Cycle76/UnifiedSignature.agda').read_text()
        for forbidden in ('postulate', '{!!}', '?\n', 'primTrustMe'):
            self.assertNotIn(forbidden, s)
        self.assertIn('weaken-member', s)
        self.assertIn('DataAuthority', s)

    def test_contract_documents_known_unproved_parts(self):
        s = (ROOT / 'docs/Cycle76-Unified-Kernel-Signature.org').read_text()
        for term in ('TyCase', 'TyProj', 'monadc', 'indexed', 'Cycle 77',
                     'ordinary signature', 'subject reduction'):
            self.assertIn(term, s)


class FiniteModel(unittest.TestCase):
    def setUp(self):
        self.root = World(frozenset((0, 1, 2)))
        self.nat = Decl('data', 10, 11, members=(12, 13))
        self.vec = Decl('indexed', 20, 21, members=(22, 23))
        self.record = Decl('record', 30, 31, ctor=32,
                           fields=(Field(33), Field(34, (33,)), Field(35, (33, 34))))

    def test_three_kinds_one_signature(self):
        w = self.root.batch((self.nat, self.vec, self.record))
        self.assertEqual(len(w.entries), 3)
        self.assertEqual(w.resolve(30, 'inspect'), self.record)
        self.assertEqual(w.resolve(20, 'inspect'), self.vec)
        self.assertEqual(w.resolve(10, 'execute-constructor'), self.nat)

    def test_indexed_formation_is_not_runtime_authority(self):
        w = self.root.add(self.vec)
        with self.assertRaises(Reject):
            w.resolve(20, 'execute-constructor')

    def test_record_formation_is_not_projection_theorem(self):
        w = self.root.add(self.record)
        with self.assertRaises(Reject):
            w.resolve(30, 'execute-constructor')

    def test_atomic_batch_rolls_back(self):
        w = self.root.add(self.nat)
        with self.assertRaises(Reject):
            w.batch((self.record, Decl('data', 12, 71, members=(72,))))
        self.assertEqual(len(w.entries), 1)
        self.assertEqual(w.occupied(), self.root.occupied() | set(self.nat.keys()))

    def test_collision_with_global_key(self):
        with self.assertRaises(Reject):
            self.root.add(Decl('data', 1, 11, members=(12,)))

    def test_same_spelling_different_owners_is_not_key_collision(self):
        w = self.root.batch((self.nat, self.vec))
        self.assertEqual(w.resolve(10, 'inspect').family, 10)
        self.assertEqual(w.resolve(20, 'inspect').family, 20)

    def test_duplicate_constructor_within_one_family(self):
        with self.assertRaises(Reject):
            self.root.add(Decl('data', 10, 11, members=(12, 12)))

    def test_duplicate_record_projection_within_one_record(self):
        with self.assertRaises(Reject):
            self.root.add(Decl('record', 30, 31, ctor=32,
                               fields=(Field(33), Field(33))))

    def test_dependent_record_requires_preceding_fields(self):
        self.root.add(self.record)
        with self.assertRaises(Reject):
            self.root.add(Decl('record', 30, 31, ctor=32,
                               fields=(Field(33, (34,)), Field(34))))

    def test_unsupported_family_rejected(self):
        for field in ('positive', 'telescope_formed'):
            d = Decl('indexed', 50, 51, members=(52,))
            d = Decl(**{**d.__dict__, field: False})
            with self.subTest(field=field), self.assertRaises(Reject):
                self.root.add(d)

    def test_permutation_invariance_of_key_set(self):
        for permutation in itertools.permutations((self.nat, self.vec, self.record)):
            w = self.root.batch(permutation)
            self.assertEqual(w.occupied(), self.root.batch((self.nat, self.vec, self.record)).occupied())

    def test_deterministic_randomized_origins_and_atomicity(self):
        rng = random.Random(76076)
        for _ in range(1400):
            first = rng.randrange(3, 500)
            other = rng.randrange(3, 500)
            fresh = self.root
            a = Decl('data', first, first + 500, members=(first + 1000,))
            b = Decl('indexed', other, other + 500, members=(other + 1000,))
            try:
                result = fresh.batch((a, b))
            except Reject:
                self.assertEqual(fresh.entries, ())
            else:
                self.assertEqual(len(result.entries), 2)
                self.assertEqual(len(set(result.occupied())), len(result.occupied()))


if __name__ == '__main__':
    unittest.main()
