"""Cycle 87 structural contracts and independent ordered-family finite model.

Important: This suite does NOT execute Monad. Its source assertions and
independent finite interpreter check intended invariants and regressions;
only a production monadc driver can validate the Monad implementation.
"""
from __future__ import annotations
from dataclasses import dataclass
from pathlib import Path
from random import Random
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
AGDA = ROOT / 'Syntax/Agda/Core'


def src(name):
    return (AGDA / name).read_text(encoding='utf-8')


class SourceContracts(unittest.TestCase):
    def test_paper_modules_and_no_parallel_ast(self):
        for name in ('Checkers/KernelLinkedAdmission.mon',
                     'Checkers/KernelLinkedExamples.mon',
                     'Syntax/KernelSignature.mon'):
            with self.subTest(name=name):
                content = src(name)
                self.assertIn(';;; Commentary:', content)
                self.assertIn(';;; Code:', content)
                self.assertIn(';;; I.', content)
                self.assertNotIn('unsafeCoerce', content)
                self.assertNotIn('postulate ', content)
                self.assertNotIn('{!!}', content)
                self.assertNotIn('data SCExpr', content)
                self.assertGreaterEqual(len(content.splitlines()), 140)

    def test_original_kernel_spine_extended_not_replaced(self):
        signature = src('Syntax/KernelSignature.mon')
        self.assertEqual(signature.count('data KernelSignature ::'), 1)
        self.assertIn('KernelLinkedData :', signature)
        self.assertIn('(prefix : KernelSignature Σ occupied)', signature)
        self.assertIn('LinkedClosedFormation prefix family', signature)
        self.assertIn('LinkedConstructorForms prefix id Empty cs', signature)
        self.assertIn('EarlierOriginal : DataMember', signature)
        self.assertIn('EarlierLinked : LinkedDataMember', signature)
        self.assertIn('LinkedRecursive : LinkedFieldFormation', signature)
        for token in ('ThroughLinkedData', 'ThroughLinkedIndexed',
                      'ThroughLinkedRecord', 'LinkedThroughOriginal',
                      'LinkedThroughLinked', 'LinkedThroughRecord',
                      'lookup-kernel-linked', 'lookup-linked-head',
                      'kernel-globals (KernelLinkedData',
                      'kernel-keys (KernelLinkedData'):
            self.assertIn(token, signature)

    def test_source_formation_replays_real_obligations(self):
        c = src('Checkers/KernelLinkedAdmission.mon')
        for token in ('same-scoped A (Global family)',
                      'decide-no-self family A',
                      'lookup-kernel-data prefix previous',
                      'lookup-kernel-linked prefix previous',
                      'EarlierOriginal member', 'EarlierLinked member',
                      'apart-nat family (family-id older)',
                      'sort-proof fuel (kernel-globals prefix) Γ A',
                      'stage-family family', 'closed-evidence level',
                      'unique-keys (family-keys family)',
                      'fresh-ordinary (kernel-globals prefix)',
                      'disjoint-keys (family-keys family) (kernel-keys prefix)',
                      'parameter-quantity p',
                      'check-linked-constructor fuel prefix family',
                      'bound-linked-forms level forms'):
            self.assertIn(token, c)
        self.assertRegex(c, r'LinkedCertified universe safe\s+forms bounds unique fresh')
        self.assertIn('BoundedLinkedForms forms level', src('Syntax/KernelSignature.mon'))

    def test_transaction_keeps_the_same_nominal_authority(self):
        adm = src('Checkers/KernelAdmission.mon')
        for token in ('DeclareLinkedData', 'LinkedDataRejected',
                      'certify-linked fuel kernel family',
                      'KernelLinkedData kernel family certificate distinct',
                      'request-keys (DeclareLinkedData',
                      'request-phase (DeclareLinkedData'):
            self.assertIn(token, adm)
        self.assertEqual(adm.count('data KernelRequest :: Set'), 1)

    def test_proof_relevant_native_typing_and_synthesis(self):
        typing = src('Rules/KernelCaseTyping.mon')
        bidir = src('Checkers/KernelBidirectional.mon')
        sorts = src('Checkers/KernelTypeFormation.mon')
        self.assertEqual(typing.count('data KernelHasType ::'), 1)
        for token in ('KLinkedFamily :', 'KLinkedConstructor :',
                      'KernelCheckedFields kernel Γ',
                      'linked-head-constructor head'):
            self.assertIn(token, typing)
        for token in ('lookup-linked-head kernel c',
                      'check-native-fields fuel kernel Γ valid',
                      'same-scoped result (Global (linked-head-family head))',
                      'KLinkedConstructor head args fields',
                      'lookup-kernel-linked kernel id'):
            self.assertIn(token, bidir)
        self.assertIn('KLinkedFamily member', sorts)

    def test_native_examples_are_real_program_requests(self):
        e = src('Checkers/KernelLinkedExamples.mon')
        for token in ('shade : DataFamily 0', 'pigment : DataFamily 0',
                      'palette : DataFamily 0', 'Global 8701', 'Global 8711',
                      'Global 8721', 'nested-palette',
                      'DeclareClosedData shade', 'DeclareLinkedData pigment',
                      'DeclareLinkedData palette',
                      'replay-program-report 768 SigNil Empty linked-program',
                      'inspect-kernel-work 768 SigNil Empty linked-program',
                      'forward-palette', 'collision-program',
                      'negative-program', 'future-program', 'wrong-field',
                      'missing-field', 'wrong-nominal-origin', 'late-rejection'):
            self.assertIn(token, e)

    def test_local_import_closure(self):
        sys.path.insert(0, str(ROOT / 'tools'))
        from cycle81_core_audit import inspect
        report = inspect(ROOT)
        self.assertEqual(report['missing_edge_count'], 0, report)

    def test_native_gate_is_never_fake_success(self):
        g = (ROOT / 'tests/run_cycle87_monadc.sh').read_text()
        self.assertIn('MONAD_CYCLE87_NATIVE_DRIVER', g)
        self.assertIn('KernelLinkedExamples.mon', g)
        self.assertIn('BLOCKED', g)
        self.assertIn('exit 2', g)


@dataclass(frozen=True)
class Field:
    kind: str
    ref: int = 0


@dataclass(frozen=True)
class Family:
    identity: int
    module: int
    constructors: tuple


@dataclass(frozen=True)
class Constructor:
    identity: int
    fields: tuple
    target: int


class AdmissionError(Exception):
    pass


# Independently modeled *restricted* ordered family formation. It validates
# identity and field dependencies; it cannot construct KernelHasType proofs.
def admit_ordered(families):
    keys = set()
    kinds = {}
    constructors = {}
    for fam in families:
        new_ids = (fam.identity, fam.module) + tuple(c.identity for c in fam.constructors)
        if len(set(new_ids)) != len(new_ids) or (keys & set(new_ids)):
            raise AdmissionError('nominal clash')
        for con in fam.constructors:
            if con.target != fam.identity:
                raise AdmissionError('wrong return')
            for fld in con.fields:
                if fld.kind == 'self' and fld.ref != fam.identity:
                    raise AdmissionError('invalid self')
                if fld.kind == 'former' and fld.ref not in kinds:
                    raise AdmissionError('forward reference')
                if fld.kind == 'former' and fld.ref == fam.identity:
                    raise AdmissionError('self must be directly positive')
                if fld.kind == 'negative':
                    raise AdmissionError('negative occurrence')
                if fld.kind not in ('self', 'former', 'unit'):
                    raise AdmissionError('unsupported field')
        keys.update(new_ids)
        kinds[fam.identity] = fam
        constructors.update({c.identity: (fam.identity, c.fields) for c in fam.constructors})
    return kinds, constructors


def type_of(value, constructors, fuel=200):
    if fuel <= 0:
        raise AdmissionError('fuel')
    if value == ('unit',):
        return 'unit'
    if not isinstance(value, tuple) or len(value) != 2:
        raise AdmissionError('malformed value')
    c, args = value
    if c not in constructors:
        raise AdmissionError('foreign constructor')
    family, domains = constructors[c]
    if len(args) != len(domains):
        raise AdmissionError('arity')
    for fld, actual in zip(domains, args):
        required = fld.ref if fld.kind in ('self', 'former') else 'unit'
        if type_of(actual, constructors, fuel-1) != required:
            raise AdmissionError('wrong field')
    return family


SHADE = Family(8701, 8700, (Constructor(8702, (), 8701), Constructor(8703, (), 8701)))
PIGMENT = Family(8711, 8710, (Constructor(8712, (Field('former', 8701),), 8711),))
PALETTE = Family(8721, 8720, (
    Constructor(8722, (), 8721),
    Constructor(8723, (Field('former', 8701), Field('former', 8711), Field('self', 8721)), 8721)))


class OrderedModel(unittest.TestCase):
    def test_ordered_success_and_nested_constructors(self):
        kinds, cs = admit_ordered((SHADE, PIGMENT, PALETTE))
        self.assertEqual(len(kinds), 3)
        light = (8702, ())
        dark = (8703, ())
        ink = (8712, (dark,))
        empty = (8722, ())
        palette = (8723, (light, ink, empty))
        nested = (8723, (dark, ink, palette))
        self.assertEqual(type_of(nested, cs), 8721)

    def test_forward_family_rejected(self):
        with self.assertRaisesRegex(AdmissionError, 'forward'):
            admit_ordered((SHADE, PALETTE, PIGMENT))

    def test_declaration_collisions_and_bad_return(self):
        with self.assertRaisesRegex(AdmissionError, 'clash'):
            admit_ordered((SHADE, PIGMENT, SHADE))
        with self.assertRaisesRegex(AdmissionError, 'return'):
            admit_ordered((SHADE, Family(9901, 9900, (Constructor(9902, (), 9999),))))

    def test_negative_and_unsupported_fields(self):
        for kind in ('negative', 'untyped', 'higher-order'):
            with self.subTest(kind=kind), self.assertRaises(AdmissionError):
                bad = Family(9001, 9000, (Constructor(9002, (Field(kind, 9001),), 9001),))
                admit_ordered((SHADE, bad))

    def test_bad_nominal_origin_and_wrong_arity(self):
        _, cs = admit_ordered((SHADE, PIGMENT, PALETTE))
        for malformed in ((8702, (('unit',),)), (8712, ()), (8712, (('unit',),)),
                          (8723, ((8702, ()), (8702, ()), (8722, ())))):
            with self.subTest(malformed=malformed), self.assertRaises(AdmissionError):
                type_of(malformed, cs)

    def test_repeated_random_linked_family_chains(self):
        rng = Random(870087)
        for i in range(5000):
            first = Family(100000+i*10, 100001+i*10,
                           (Constructor(100002+i*10, (), 100000+i*10),))
            second = Family(100003+i*10, 100004+i*10,
                            (Constructor(100005+i*10, (Field('former', first.identity),), 100003+i*10),))
            third = Family(100006+i*10, 100007+i*10,
                           (Constructor(100008+i*10, (Field('former', second.identity),), 100006+i*10),))
            _, constructors = admit_ordered((first, second, third))
            base = (first.constructors[0].identity, ())
            value = (third.constructors[0].identity,
                     ((second.constructors[0].identity, (base,)),))
            self.assertEqual(type_of(value, constructors), third.identity)
            target = rng.choice((first.identity, second.identity, third.identity))
            corrupt = Family(100009+i*10, 100001+i*10,
                             (Constructor(11000000+i, (Field('former', target),), 100009+i*10),))
            with self.assertRaises(AdmissionError):
                admit_ordered((first, second, third, corrupt))

    def test_finite_mutations_reject_incorrect_field(self):
        rng = Random(872187)
        _, constructors = admit_ordered((SHADE, PIGMENT, PALETTE))
        bad = [('unit',), (8702, ()), (8703, ()), (8722, ()), (8712, ((8703, ()),))]
        for _ in range(5000):
            wrong = rng.choice(bad[:3] + bad[3:])
            candidate = (8723, (wrong, ('unit',), (8722, ())))
            with self.assertRaises(AdmissionError):
                type_of(candidate, constructors)


if __name__ == '__main__':
    unittest.main()
