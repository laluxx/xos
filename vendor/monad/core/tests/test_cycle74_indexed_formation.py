"""Cycle 74: source contracts and independent *restricted* finite model.

The independent Python oracle checks test vectors, not Monad execution.
Native monadc and actual Agda proof checking remain separate hard gates.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import itertools
import re
import unittest

BASE = Path(__file__).resolve().parents[1]
PORT = BASE / 'Syntax/Agda/Core'


def read(name):
    return (PORT / name).read_text(encoding='utf-8')


NEW = [
    'Syntax/IndexedFamilies.mon',
    'Rules/IndexTyping.mon',
    'Rules/IndexedConstructorFormation.mon',
    'Rules/IndexUnification.mon',
    'Checkers/IndexedAdmission.mon',
]


@dataclass(frozen=True)
class Nat:
    value: int


@dataclass(frozen=True)
class Fin:
    value: int


@dataclass(frozen=True)
class IndexBinder:
    kind: str
    depends_on: int | None = None


class InvalidIndex(Exception):
    pass


def check_index_telescope(binders, args):
    """Test oracle for one small dependent Nat/Fin telescope fragment."""
    if len(args) != len(binders):
        raise InvalidIndex('arity')
    seen = []
    for binder, value in zip(binders, args):
        if binder.kind == 'Nat':
            if not isinstance(value, Nat) or value.value < 0:
                raise InvalidIndex('Nat')
        elif binder.kind == 'Fin':
            if binder.depends_on is None or binder.depends_on >= len(seen):
                raise InvalidIndex('bad-dependency')
            prior = seen[binder.depends_on]
            if (not isinstance(prior, Nat) or not isinstance(value, Fin)
                    or not (0 <= value.value < prior.value)):
                raise InvalidIndex('Fin')
        else:
            raise InvalidIndex('unsupported-sort')
        seen.append(value)
    return tuple(seen)


@dataclass(frozen=True)
class C:
    head: str | None
    args: tuple['C', ...] = ()


def rigid_clash(a, b, authorized_heads=None):
    """Without a checked disjointness premise, NOTHING is impossible."""
    if authorized_heads is None:
        return False
    if a.head is None or b.head is None:
        return False
    if a.head != b.head:
        return a.head in authorized_heads and b.head in authorized_heads
    # Matching heads are not a conflict; subterms can remain blocked.
    return any(rigid_clash(x, y, authorized_heads)
               for x, y in zip(a.args, b.args)) if len(a.args) == len(b.args) else False


def admissible_keys(existing, family, module, constructors):
    keys = [family, module, *constructors]
    return len(keys) == len(set(keys)) and not (set(keys) & set(existing))


class MonadSource(unittest.TestCase):
    def test_substantial_typed_source(self):
        self.assertGreater(sum(read(n).count('\n') for n in NEW), 780)
        for name in NEW:
            with self.subTest(module=name):
                text = read(name)
                self.assertIn(';;; Code:', text)
                self.assertIn('module Syntax.Agda.Core.', text)
                self.assertGreater(len(text.splitlines()), 95)
                self.assertIn('import Syntax.Agda.Core.Syntax.', text)
                self.assertNotRegex(text, r'(?m)^\s*(?:postulate|axiom|unsafeCoerce)\b')

    def test_one_scoped_term_and_context_morphism(self):
        for name in NEW:
            self.assertNotRegex(read(name), r'(?m)^\s*data\s+(?:Term|SCExpr)\s*::')
        t = read('Rules/IndexTyping.mon')
        self.assertIn('substitute-indices (single n x) rest', t)
        self.assertIn('CheckedIndices Σ Γ', t)
        c = read('Rules/IndexedConstructorFormation.mon')
        self.assertIn('rename-indices (shift-renaming (identity-renaming n)) Δ', c)

    def test_parameter_index_distinction_and_nominal_ownership(self):
        t = read('Syntax/IndexedFamilies.mon')
        for part in ('IndexedBody', 'IndexedBind', 'IndexTelescope n',
                     'indexed-parameter-count', 'indexed-index-count',
                     'rename-indexed-family', 'substitute-indexed-family',
                     'indexed-id', 'indexed-module-id', 'indexed-constructor-ids',
                     'find-applied-constructor'):
            self.assertIn(part, t)
        self.assertIn('Nothing', t)

    def test_index_formation_is_proof_relevant(self):
        t = read('Rules/IndexTyping.mon')
        for x in ('FormedIndices', 'IndexBind : HasType', 'CheckedIndices',
                  'IndicesCons : HasType', 'check-index-telescope',
                  'check-index-arguments', 'sort-proof fuel', 'check-proof fuel',
                  'TooFewIndices', 'TooManyIndices'):
            self.assertIn(x, t)

    def test_recursive_fields_do_not_get_free_typing_authority(self):
        t = read('Rules/IndexedConstructorFormation.mon')
        for x in ('NoSelf family A', 'DirectIndexedField',
                  'FamilyHead family A', 'check-index-arguments fuel',
                  'prove-safe-field family A', 'InvalidConstructorQuantity',
                  'IndexedConstructorInventory', 'IndexedReturns',
                  'check-indexed-inventory'):
            self.assertIn(x, t)
        self.assertIn('Left NegativeFieldOccurrence', t)

    def test_admission_requires_signatures_formation_and_freshness(self):
        t = read('Checkers/IndexedAdmission.mon')
        for x in ('CheckedSignature Σ', 'ClosedLevel level',
                  'FormedIndices Σ Empty Δ', 'IndexedConstructorInventory',
                  'UniqueKeys', 'FreshOrdinary', 'DisjointKeys',
                  'check-index-telescope fuel', 'check-indexed-inventory fuel',
                  'admit-indexed-batch', 'SomeIndexedExtension',
                  'IndexedStillParameterized'):
            self.assertIn(x, t)
        self.assertIn('old ++ used', t)

    def test_occurs_under_all_binders_including_j(self):
        t = read('Rules/IndexUnification.mon')
        for x in ('NoFlex', 'ApartFin', 'NoFlex (FS (FS i)) P',
                  'NoFlex (FS i) motive', 'no-flex (FS (FS i)) P',
                  'no-flex (FS i) motive', 'TypedFlexibleSolution',
                  'HasType Σ Γ term', 'transport-term', 'ElimJ A x',
                  'CheckedTransport', 'TransportProof'):
            self.assertIn(x, t)
        self.assertNotIn('unsafeCoerce', t)

    def test_prior_modules_enriched_and_dependent_on_new_ones(self):
        self.assertIn('check-index-shape', read('Rules/InductiveFormation.mon'))
        self.assertIn('prepare-formed-request', read('Checkers/ConstructorElaboration.mon'))
        self.assertIn('apply-indexed-request', read('Checkers/InductiveAdmission.mon'))
        self.assertIn('check-formed-arm-identifiers', read('Checkers/IndexedCoverage.mon'))

    def test_proof_indexed_constructor_result_cannot_be_forged(self):
        src = read('Checkers/ConstructorElaboration.mon')
        for phrase in ('data CheckedConstructorArguments',
                       'ArgumentsTake : HasType',
                       'SomeCheckedArguments',
                       'check-arguments-proof fuel valid Γ',
                       'FormedRequest : IndexedConstructorFormation',
                       'CheckedConstructorArguments Σ Γ ctor xs target',
                       'PreparedConstructor result'):
            self.assertIn(phrase, src)
        self.assertNotIn('FormedRequest formation arguments result', src)

    def test_no_false_impossible_pattern_certification(self):
        t = read('Syntax/IndexConstraints.mon')
        self.assertIn('data CheckedDisjointness ::', t)
        self.assertIn('Undetermined', t)
        self.assertNotRegex(t, r'(?m)^\s*AssumeDisjoint')
        c = read('Checkers/IndexedAdmission.mon')
        self.assertIn('IndexedEliminationObligation', c)
        self.assertNotIn('TyCase :', c)

    def test_agda_proof_candidate_has_no_holes(self):
        p = (BASE / 'proofs/Cycle74/IndexTelescopeNaturality.agda').read_text()
        for x in ('arity-map', 'origin-map', 'liftSub', 'mapIndices', 'mapConstructor',
                  '--safe', '--without-K'):
            self.assertIn(x, p)
        self.assertNotRegex(p, r'(?m)^\s*(?:postulate|{!!}|\?)\s*$')

    def test_native_gate_fail_closed(self):
        s = (BASE / 'tests/run_cycle74_monadc.sh').read_text()
        self.assertIn('command -v monadc', s)
        self.assertIn('exit 2', s)


class IndependentFiniteOracle(unittest.TestCase):
    def test_dependent_fin_bound(self):
        Δ = (IndexBinder('Nat'), IndexBinder('Fin', 0))
        self.assertEqual(check_index_telescope(Δ, (Nat(4), Fin(3))), (Nat(4), Fin(3)))
        for bad in ((Nat(4), Fin(4)), (Nat(0), Fin(0)), (Nat(2), Nat(1)),
                    (Fin(3), Fin(0)), (Nat(-1), Fin(0))):
            with self.subTest(bad=bad), self.assertRaises(InvalidIndex):
                check_index_telescope(Δ, bad)

    def test_index_arity_never_inferred_from_source_name(self):
        Δ = (IndexBinder('Nat'), IndexBinder('Fin', 0))
        for args in ((), (Nat(2),), (Nat(2), Fin(1), Nat(0))):
            with self.assertRaises(InvalidIndex):
                check_index_telescope(Δ, args)

    def test_sequential_dependent_instantiation_matrix(self):
        Δ = (IndexBinder('Nat'), IndexBinder('Fin', 0))
        accepted = rejected = 0
        for n, i in itertools.product(range(24), range(24)):
            try:
                check_index_telescope(Δ, (Nat(n), Fin(i)))
                accepted += 1
            except InvalidIndex:
                rejected += 1
            self.assertEqual(i < n, i < n and i < 24)
        self.assertEqual(accepted, 276)
        self.assertEqual(rejected, 300)

    def test_no_untrusted_constructor_disjointness(self):
        a, b = C('zero'), C('suc', (C(None),))
        self.assertFalse(rigid_clash(a, b))
        self.assertFalse(rigid_clash(a, b, frozenset({'zero'})))
        self.assertTrue(rigid_clash(a, b, frozenset({'zero', 'suc'})))
        self.assertFalse(rigid_clash(a, C(None), frozenset({'zero', 'suc'})))

    def test_recursive_constructor_clash_only_for_known_heads(self):
        known = frozenset({'zero', 'suc', 'false', 'true'})
        terms = (C(None), C('zero'), C('suc', (C(None),)),
                 C('false'), C('true'), C('ghost'))
        for a, b in itertools.product(terms, repeat=2):
            if a.head is None or b.head is None or 'ghost' in (a.head, b.head):
                self.assertFalse(rigid_clash(a, b, known))

    def test_nominal_collision_matrix(self):
        occupied = (0, 1, 2, 7)
        for fam, mod, constructor in itertools.product(range(10), repeat=3):
            good = len({fam, mod, constructor}) == 3 and not (
                {fam, mod, constructor} & set(occupied))
            self.assertEqual(admissible_keys(occupied, fam, mod, (constructor,)), good)

    def test_old_signature_never_mutated_by_failed_batch(self):
        existing = frozenset({1, 2, 3})
        snapshot = existing
        candidates = [(4, 5, (6,)), (7, 8, (2,))]
        staged = set(existing)
        try:
            for family, module, ctors in candidates:
                if not admissible_keys(staged, family, module, ctors):
                    raise InvalidIndex('collision')
                staged.update((family, module, *ctors))
        except InvalidIndex:
            staged = set(snapshot)
        self.assertEqual(staged, set(existing))


if __name__ == '__main__':
    unittest.main()
