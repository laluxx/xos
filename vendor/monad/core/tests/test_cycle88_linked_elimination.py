"""Cycle 88: linked elimination and ι rules, source contracts and finite models.

No Monad compiler is supplied here. These checks neither execute the Monad
source nor establish subject reduction in Agda. They detect disconnects and
provide an independently implemented, bounded model of the closed fragment.
"""
from __future__ import annotations
from dataclasses import dataclass
from pathlib import Path
from random import Random
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
AGDA = ROOT / 'Syntax' / 'Agda' / 'Core'


def src(path: str) -> str:
    return (AGDA / path).read_text('utf-8')


class CoreContracts(unittest.TestCase):
    def test_no_parallel_expression_language(self):
        for path in (
            'Rules/KernelCaseTyping.mon',
            'Checkers/KernelLinkedCaseReplay.mon',
            'Checkers/KernelLinkedIotaReplay.mon',
            'Checkers/KernelLinkedEliminationExamples.mon',
        ):
            with self.subTest(path=path):
                content = src(path)
                self.assertIn(';;; Commentary:', content)
                self.assertIn(';;; Code:', content)
                self.assertIn(';;; I.', content)
                self.assertNotIn('unsafeCoerce', content)
                self.assertNotIn('postulate ', content)
                self.assertNotIn('{!!}', content)
                self.assertNotIn('data SCExpr', content)
                self.assertNotIn('data KernelSignature ::', content)

    def test_two_case_origins_same_judgment(self):
        rules = src('Rules/KernelCaseTyping.mon')
        self.assertEqual(1, rules.count('data KernelNativeCase ::'))
        self.assertEqual(1, rules.count('data KernelConverts ::'))
        self.assertEqual(1, rules.count('data KernelHasType ::'))
        for token in ('KernelCaseRule :', 'KernelLinkedCaseRule :',
                      'LinkedDataMember kernel family',
                      'KernelCheckedBranches kernel Γ',
                      'KNativeCase :', 'KCIotaNative :',
                      'kernel-native-provenance',
                      'LinkedCaseOrigin family member',
                      'kernel-native-type (KernelLinkedCaseRule',
                      'kernel-native-branches (KernelLinkedCaseRule'):
            self.assertIn(token, rules)

    def test_former_case_goes_through_genuine_prefix_lookup(self):
        checker = src('Checkers/KernelBidirectional.mon')
        for token in ('lookup-kernel-data kernel family',
                      'check-native-linked-case fuel kernel Γ valid',
                      'lookup-kernel-linked kernel family',
                      'FoundLinked declaration formation member',
                      'check-kernel-global-sort fuel kernel Γ family',
                      'KernelContextExtend valid family-formed',
                      'exact-coverage (constructor-identifiers constructors) arms',
                      'check-native-branches fuel kernel Γ valid',
                      'KernelLinkedCaseRule declaration member',
                      's P typed motive-level motive-formed branches'):
            self.assertIn(token, checker)
        self.assertLess(checker.index('exact-coverage (constructor-identifiers constructors) arms',
                                      checker.index('check-native-linked-case :')),
                        checker.index('check-native-branches fuel kernel Γ valid',
                                      checker.index('check-native-linked-case :')))

    def test_proof_relevant_replay_and_provenance(self):
        cases = src('Checkers/KernelLinkedCaseReplay.mon')
        iota = src('Checkers/KernelLinkedIotaReplay.mon')
        for token in ('data LinkedCaseCertificate ::',
                      'LinkedDataMember kernel declaration',
                      'KernelHasType kernel Γ s',
                      'KernelHasType kernel (Extend Γ',
                      'KernelCheckedBranches kernel Γ',
                      'public-synth-native fuel kernel Γ',
                      'KNativeCase', 'KernelLinkedCaseRule',
                      'same-fields arms (kernel-native-alternatives branches)',
                      'same-scoped A (instantiate n motive s)',
                      'linked-case-typing'):
            self.assertIn(token, cases)
        for token in ('data LinkedIotaCertificate ::',
                      'ExactNativeIota kernel Γ family',
                      'kernel-native-provenance',
                      'LinkedCaseOrigin declaration member',
                      'OriginalCaseOrigin _ _ → Left LinkedIotaWrongOrigin',
                      'replay-exact-native-iota',
                      'linked-iota-source-typing', 'linked-iota-target-typing',
                      'linked-iota-conversion'):
            self.assertIn(token, iota)

    def test_shared_iota_procedure_retained(self):
        code = src('Checkers/KernelNativeIotaReplay.mon')
        self.assertEqual(1, code.count('reconstruct-native-iota :'))
        self.assertIn('Right (NativeInferred A (KNativeCase checked))', code)
        self.assertIn('find-native-redex checked', code)
        self.assertIn('KCIotaNative checked id args body', code)
        self.assertIn('check-native-term fuel kernel Γ target result', code)
        self.assertNotIn('(KNativeCase (KernelCaseRule', code)
        selection = src('Checkers/KernelNativeBranchSelection.mon')
        for tok in ('CaseConstructorHead', 'CaseBranchSelection',
                    'CaseIotaRedex', 'constructor-from-case checked',
                    'select-case-branch checked id', 'scrutinee-equality',
                    'branch-equality', 'apply-constructor-branch body fields'):
            self.assertIn(tok, selection)

    def test_atomic_program_and_compiler_handoff(self):
        goals = src('Rules/KernelProgramGoals.mon')
        checking = src('Checkers/KernelProgramChecking.mon')
        judgment = src('Rules/KernelProgramEvidence.mon')
        for token in ('GoalLinkedCase :', 'GoalLinkedIota :',
                      'GoalHasLinkedCase :', 'GoalHasLinkedIota :'):
            self.assertIn(token, goals)
        for token in ('replay-linked-case fuel kernel Γ',
                      'replay-exact-linked-iota fuel kernel Γ',
                      'GoalHasLinkedCase proof', 'GoalHasLinkedIota proof'):
            self.assertIn(token, checking)
        for token in ('linked-case-typing certificate',
                      'linked-iota-source-typing certificate',
                      'linked-iota-target-typing certificate',
                      'linked-iota-conversion certificate'):
            self.assertIn(token, judgment)
        self.assertNotIn('GoalLinkedIota', src('Checkers/KernelTypedHandoff.mon'))
        self.assertIn('judgments-of goals checked', src('Checkers/KernelTypedHandoff.mon'))

    def test_annotated_lambda_synthesis_checks_pi_formation(self):
        bidir = src('Checkers/KernelBidirectional.mon')
        for tok in ('synth-native (S fuel) kernel Γ valid (Lam A body)',
                    'native-sort fuel kernel Γ valid A',
                    'KernelContextExtend valid formed',
                    'synth-native fuel kernel (Extend Γ A) extended body',
                    'native-sort fuel kernel (Extend Γ A) extended B',
                    'NativeInferred (Pi A B)', 'KLambda formed body-proof'):
            self.assertIn(tok, bidir)

    def test_real_monad_programs_and_bad_cases(self):
        examples = src('Checkers/KernelLinkedEliminationExamples.mon')
        for token in ('DeclareClosedData shade', 'DeclareLinkedData pigment',
                      'DeclareLinkedData palette', 'pigment-motive : Term 1',
                      'pigment-case = Case black-ink',
                      'pigment-reduct = App', 'palette-computation',
                      'GoalLinkedCase 8711', 'GoalLinkedIota 8711',
                      'GoalLinkedCase 8721', 'GoalLinkedIota 8721',
                      'replay-program-report 1024 SigNil Empty pigment-computation',
                      'inspect-kernel-work 1024 SigNil Empty pigment-computation',
                      'missing-pigment-branch', 'foreign-family-case',
                      'forged-linked-target', 'forged-linked-type',
                      'wrong-linked-branch', 'unsaturated-linked-scrutinee',
                      'late-linked-failure'):
            self.assertIn(token, examples)

    def test_import_closure(self):
        sys.path.insert(0, str(ROOT / 'tools'))
        from cycle81_core_audit import inspect
        report = inspect(ROOT)
        self.assertEqual(0, report['missing_edge_count'], report)

    def test_native_gate_fails_closed(self):
        gate = (ROOT / 'tests/run_cycle88_monadc.sh').read_text()
        self.assertIn('MONAD_CYCLE88_NATIVE_DRIVER', gate)
        self.assertIn('BLOCKED', gate)
        self.assertIn('exit 2', gate)


# Independent finite model. Constructor/family identity and saturation are
# enforced by this interpreter, not inferred from source-contract searches.
@dataclass(frozen=True)
class Constructor:
    id: int
    family: int
    fields: tuple[int, ...]


@dataclass(frozen=True)
class Family:
    id: int
    constructors: tuple[Constructor, ...]


class Rejected(Exception):
    pass


SHADE = Family(8701, (Constructor(8702, 8701, ()), Constructor(8703, 8701, ())))
PIGMENT = Family(8711, (Constructor(8712, 8711, (8701,)),))
PALETTE = Family(8721, (Constructor(8722, 8721, ()), Constructor(8723, 8721, (8701, 8711, 8721))))


def admit(families):
    kinds = {}
    constructors = {}
    keys = set()
    for fam in families:
        if fam.id in keys:
            raise Rejected('family collision')
        for c in fam.constructors:
            if c.id in keys or c.id in {x.id for x in fam.constructors if x != c} or c.id == fam.id:
                raise Rejected('constructor collision')
            if c.family != fam.id:
                raise Rejected('wrong return')
            for required in c.fields:
                if required not in kinds and required != fam.id:
                    raise Rejected('forward or foreign dependency')
        keys.update([fam.id, *(c.id for c in fam.constructors)])
        kinds[fam.id] = fam
        constructors.update({c.id: c for c in fam.constructors})
    return kinds, constructors


def type_of(value, constructors, fuel=40):
    if fuel == 0:
        raise Rejected('out of fuel')
    if not isinstance(value, tuple) or len(value) != 2:
        raise Rejected('not a constructor value')
    id, args = value
    c = constructors.get(id)
    if c is None or len(args) != len(c.fields):
        raise Rejected('foreign/unsaturated constructor')
    for field_type, value in zip(c.fields, args):
        if type_of(value, constructors, fuel-1) != field_type:
            raise Rejected('ill-typed field')
    return c.family


def check_case(family_id, scrutinee, arms, kinds, constructors):
    family = kinds.get(family_id)
    if family is None or type_of(scrutinee, constructors) != family_id:
        raise Rejected('wrong family')
    expected = {c.id for c in family.constructors}
    if len(arms) != len(expected) or set(arms) != expected:
        raise Rejected('wrong coverage')
    if not all(callable(body) for body in arms.values()):
        raise Rejected('ill-formed branch')
    return family


def iota(family_id, scrutinee, arms, kinds, constructors):
    family = check_case(family_id, scrutinee, arms, kinds, constructors)
    id, args = scrutinee
    result = arms[id](*args)
    if type_of(result, constructors) != 8701 and family_id == 8711:
        raise Rejected('wrong motive instance')
    if type_of(result, constructors) != 8721 and family_id == 8721:
        raise Rejected('wrong motive instance')
    return result


class FiniteModel(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.kinds, cls.constructors = admit((SHADE, PIGMENT, PALETTE))
        cls.light = (8702, ())
        cls.dark = (8703, ())
        cls.ink = (8712, (cls.dark,))
        cls.empty = (8722, ())

    def test_linked_case(self):
        self.assertEqual(self.dark, iota(8711, self.ink,
            {8712: lambda shade: shade}, self.kinds, self.constructors))

    def test_original_case_not_linked(self):
        with self.assertRaises(Rejected):
            iota(8711, self.light, {8712: lambda shade: shade}, self.kinds, self.constructors)

    def test_recursive_one_layer(self):
        nested = (8723, (self.dark, self.ink, (8723, (self.light, self.ink, self.empty))))
        result = iota(8721, nested, {8722: lambda: self.empty,
                                     8723: lambda shade, ink, tail: self.empty}, self.kinds, self.constructors)
        self.assertEqual(result, self.empty)

    def test_coverage_and_branch_rejection(self):
        bad_arms = ({}, {8702: lambda: self.light},
                    {8712: lambda shade: shade, 8702: lambda: self.light},
                    {8712: None})
        for arms in bad_arms:
            with self.subTest(arms=arms), self.assertRaises(Rejected):
                iota(8711, self.ink, arms, self.kinds, self.constructors)

    def test_forged_target_is_not_the_computed_target(self):
        target = iota(8711, self.ink, {8712: lambda shade: shade}, self.kinds, self.constructors)
        self.assertNotEqual(target, self.light)

    def test_wrong_field_and_unsaturated_rejected(self):
        for x in ((8712, ()), (8712, (self.empty,)), (8712, (self.dark, self.light))):
            with self.subTest(x=x), self.assertRaises(Rejected):
                type_of(x, self.constructors)

    def test_ordered_admission_rejects_forward_reference(self):
        with self.assertRaises(Rejected):
            admit((PIGMENT, SHADE, PALETTE))

    def test_seeded_many_nested_reductions(self):
        rng = Random(880087)
        for _ in range(6000):
            shade = self.light if rng.randrange(2) == 0 else self.dark
            pigment = (8712, (shade,))
            depth = rng.randrange(1, 7)
            palette = self.empty
            for _ in range(depth):
                palette = (8723, (shade, pigment, palette))
            source_type = type_of(palette, self.constructors)
            self.assertEqual(source_type, 8721)
            target = iota(8721, palette, {
                8722: lambda: self.empty,
                8723: lambda s, p, tail: self.empty}, self.kinds, self.constructors)
            self.assertEqual(type_of(target, self.constructors), source_type)
            shade_target = iota(8711, pigment,
                                {8712: lambda s: s}, self.kinds, self.constructors)
            self.assertEqual(shade_target, shade)

    def test_seeded_invalid_constructor_mutations(self):
        rng = Random(880088)
        for _ in range(6000):
            base = self.dark if rng.randrange(2) else self.light
            mutation = rng.randrange(4)
            if mutation == 0:
                invalid = (8712, ())
            elif mutation == 1:
                invalid = (8712, (self.empty,))
            elif mutation == 2:
                invalid = (8712, (base, self.empty))
            else:
                invalid = (999999, (base,))
            with self.assertRaises(Rejected):
                iota(8711, invalid, {8712: lambda s: s},
                     self.kinds, self.constructors)


if __name__ == '__main__':
    unittest.main()
