"""Cycle 86 executable source contracts + independent finite dependent model.

These tests do not pretend that the Monad source has been compiled by monadc.
The finite reference interpreter models the intended dependent typing/reduction
invariants independently and rejects invalid constructor/case transcripts.
"""
from __future__ import annotations
from dataclasses import dataclass
from pathlib import Path
from random import Random
import re
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT / 'Syntax/Agda/Core'
FILES = {
    'typing': 'Rules/KernelCaseTyping.mon',
    'bidir': 'Checkers/KernelBidirectional.mon',
    'ctor': 'Checkers/KernelConstructorReplay.mon',
    'case': 'Checkers/KernelNativeCaseReplay.mon',
    'iota': 'Checkers/KernelNativeIotaReplay.mon',
    'examples': 'Checkers/KernelNativeTelescopeExamples.mon',
    'goals': 'Rules/KernelProgramGoals.mon',
    'checking': 'Checkers/KernelProgramChecking.mon',
    'evidence': 'Rules/KernelProgramEvidence.mon',
}


def src(key):
    return (CORE / FILES[key]).read_text(encoding='utf-8')


class MonadKernelSource(unittest.TestCase):
    def test_substantial_mathematical_modules(self):
        for k in ('typing', 'bidir', 'ctor', 'case', 'iota', 'examples'):
            with self.subTest(k=k):
                text = src(k)
                self.assertGreaterEqual(len(text.splitlines()), 95)
                self.assertIn(';;; Commentary:', text)
                self.assertIn(';;; Code:', text)
                self.assertIn(';;; I.', text)
                self.assertNotIn('data SCExpr', text)
                self.assertNotIn('unsafeCoerce', text)
                self.assertNotIn('postulate ', text)
                self.assertNotIn('{!!}', text)

    def test_one_mutually_defined_judgment_and_real_field_evidence(self):
        t = src('typing')
        self.assertEqual(t.count('data KernelHasType ::'), 1)
        for tok in ('mutual\n  data KernelConverts',
                    'data KernelCheckedFields ::', 'KFieldsEnd', 'KFieldsTake',
                    'KernelHasType kernel Γ x (parameter-type p)',
                    '(substitute-constructor (single n x) remaining)',
                    'KNativeConstructor', 'KNativeCase',
                    'data KernelCheckedBranches ::', 'KCheckedBranch',
                    'KernelCaseRule', 'KernelHasType kernel Γ scrutinee',
                    'branch-goal n constructor motive'):
            self.assertIn(tok, t)

    def test_real_mutually_recursive_field_checking(self):
        b = src('bidir')
        for tok in ('check-native-fields (S fuel) kernel Γ valid (Takes p rest) (x ∷ xs)',
                    'check-native fuel kernel Γ valid x (parameter-type p)',
                    'substitute-constructor (single n x) rest',
                    'NativeFieldsDone result (KFieldsTake checked tail)',
                    'check-native-branches (S fuel)',
                    'check-native fuel kernel Γ valid body (branch-goal n c P)',
                    'exact-coverage (constructor-identifiers constructors) arms',
                    'native-sort fuel kernel', 'KNativeConstructor certified args fields',
                    'KNativeCase checked', 'kernel-native-type checked'):
            self.assertIn(tok, b)
        self.assertIn('check-canonical-value fuel kernel Γ (resolved-family', b)

    def test_native_iota_requires_subject_reduction(self):
        t = src('typing')
        for tok in ('KCIotaNative', 'kernel-native-scrutinee case ≡ Con id args',
                    'branch-for id (kernel-native-branches case) ≡ Just body',
                    '(apply-constructor-branch body args) (kernel-native-type case)'):
            self.assertIn(tok, t)
        # Cycle 88 generalizes the same replay to certified linked cases.
        # It must not special-case the original KernelCaseRule constructor.
        r = src('iota')
        for tok in ('public-synth-native fuel kernel Γ (Case scrutinee motive arms)',
                    'NativeInferred A', 'KNativeCase checked', 'find-native-redex checked',
                    'CaseIotaRedex id args body scrutinee-equality branch-equality',
                    'check-native-term fuel kernel Γ target result',
                    'KCIotaNative checked id args body',
                    'same-scoped original source', 'same-scoped computed target',
                    'same-scoped result A'):
            self.assertIn(tok, r)

    def test_exact_replays_and_compiler_handoff(self):
        for tok in ('public-synth-native fuel kernel Γ (Con constructor args)',
                    'KNativeConstructor head fields-args fields',
                    'same-scoped computed term', 'same-scoped result A'):
            self.assertIn(tok, src('ctor'))
        for tok in ('public-synth-native fuel kernel Γ (Case scrutinee P arms)',
                    'KNativeCase checked', 'same-scoped A (kernel-native-type checked)'):
            self.assertIn(tok, src('case'))
        self.assertIn('GoalNativeIota :', src('goals'))
        self.assertIn('GoalHasNativeIota :', src('goals'))
        self.assertIn('replay-exact-native-iota fuel kernel Γ family', src('checking'))
        self.assertIn('GoalHasNativeIota proof', src('checking'))
        self.assertIn('ExactNativeIota kernel Γ family scrutinee motive arms', src('goals'))
        self.assertIn('kernel-native-branches (native-iota-case certificate) ≡ arms', src('iota'))
        self.assertIn('HasIotaEquality source target A src dst conversion', src('evidence'))

    def test_real_monad_programs_include_nested_positive_and_adversarial_cases(self):
        examples = src('examples')
        for word in ('chain-family', 'chain-one', 'chain-two',
                     'tagged-family', 'tagged-one', 'tagged-two',
                     'Equal Unit (V FZ) (V FZ)', 'GoalNativeIota 861',
                     'chain-program-report', 'chain-compiler-report',
                     'chain-negative-reports', 'replay-program-report 512 SigNil'):
            self.assertIn(word, examples)
        self.assertGreaterEqual(examples.count('chain-'), 32)

    def test_dependency_closure(self):
        sys.path.insert(0, str(ROOT / 'tools'))
        from cycle81_core_audit import inspect
        report = inspect(ROOT)
        self.assertEqual(report['missing_edge_count'], 0, report)

    def test_native_gate_remains_blocking_not_fake_pass(self):
        gate = (ROOT / 'tests/run_cycle86_monadc.sh').read_text()
        self.assertIn('BLOCKED', gate)
        self.assertIn('exit 2', gate)
        self.assertIn('MONAD_CYCLE86_NATIVE_DRIVER', gate)
        self.assertIn('KernelNativeTelescopeExamples.mon', gate)


# Independently modeled finite domain; it cannot supply Monad proof objects.
@dataclass(frozen=True)
class Base:
    tag: str

@dataclass(frozen=True)
class Fam:
    key: int

@dataclass(frozen=True)
class Eq:
    carrier: object
    left: object
    right: object

@dataclass(frozen=True)
class Trivial:
    pass

@dataclass(frozen=True)
class Refl:
    val: object

@dataclass(frozen=True)
class Con:
    key: int
    args: tuple = ()

@dataclass(frozen=True)
class Fun:
    dom: object
    body: object

@dataclass(frozen=True)
class Lam:
    dom: object
    code: str

@dataclass(frozen=True)
class Ap:
    fn: object
    arg: object

UNIT = Base('Unit')

# Each field domain depends on the successfully checked PREVIOUS values.
# Tuple (owner, telescope, returns); a callable is not used as proof authority.
SIG = {
    862: (861, (), Fam(861)),
    863: (861, (lambda p: Fam(861),), Fam(861)),
    872: (871, (), Fam(871)),
    873: (871, (lambda p: UNIT,
                lambda p: Eq(UNIT, p[0], p[0]),
                lambda p: Fam(871)), Fam(871)),
}


def infer(t, fuel=50):
    if fuel <= 0:
        raise ValueError('fuel')
    if t == Trivial():
        return UNIT
    if isinstance(t, Refl):
        carrier = infer(t.val, fuel-1)
        return Eq(carrier, t.val, t.val)
    if isinstance(t, Con):
        if t.key not in SIG:
            raise ValueError('foreign constructor')
        family, domains, result = SIG[t.key]
        if len(t.args) != len(domains):
            raise ValueError('constructor saturation')
        for i, (field, expected_domain) in enumerate(zip(t.args, domains)):
            actual = infer(field, fuel-1)
            expected = expected_domain(t.args[:i])
            if actual != expected:
                raise ValueError(('field', i, expected, actual))
        return result
    if isinstance(t, Lam):
        if t.code != 'unit':
            raise ValueError('bad lambda body')
        return Fun(t.dom, UNIT)
    if isinstance(t, Ap):
        ft = infer(t.fn, fuel-1)
        if not isinstance(ft, Fun) or infer(t.arg, fuel-1) != ft.dom:
            raise ValueError('ill-typed application')
        return ft.body
    raise ValueError('unknown term')


def checked_case(scrutinee, arms, motive=UNIT):
    family = infer(scrutinee)
    if not isinstance(family, Fam):
        raise ValueError('scrutinee not a family')
    expected_heads = {i for i, (owner, _, _) in SIG.items() if owner == family.key}
    if len(arms) != len(expected_heads) or {i for i, _ in arms} != expected_heads:
        raise ValueError('coverage or duplicate branch')
    for head, branch in arms:
        _, tel, _ = SIG[head]
        if len(tel) == 0:
            if infer(branch) != motive:
                raise ValueError('bad nullary branch')
        elif len(tel) == 1:
            if infer(branch) != Fun(Fam(family.key), motive):
                raise ValueError('bad recursive branch')
        else:
            raise ValueError('indexed branch needs extra fragment')
    return motive


def checked_iota(scrutinee, arms, target, expected=UNIT):
    if checked_case(scrutinee, arms) != expected:
        raise ValueError('bad motive')
    if not isinstance(scrutinee, Con):
        raise ValueError('neutral')
    arm = dict(arms)[scrutinee.key]
    result = arm
    for argument in scrutinee.args:
        result = Ap(result, argument)
    if result != target:
        raise ValueError('forged endpoint')
    if infer(result) != expected:
        raise ValueError('failed subject reduction')
    return result


class FiniteDependentModel(unittest.TestCase):
    def test_recursive_constructor_field_is_checked_inside_kernel(self):
        leaf = Con(862)
        one = Con(863, (leaf,))
        two = Con(863, (one,))
        self.assertEqual(infer(two), Fam(861))
        for invalid in (Con(863), Con(863, (Trivial(),)),
                        Con(862, (leaf,)), Con(999, (leaf,))):
            with self.subTest(invalid=invalid), self.assertRaises(ValueError):
                infer(invalid)

    def test_dependent_second_domain_uses_actual_first_argument(self):
        empty = Con(872)
        one = Con(873, (Trivial(), Refl(Trivial()), empty))
        self.assertEqual(infer(one), Fam(871))
        bad = (Con(873, (Trivial(), Trivial(), empty)),
               Con(873, (Trivial(), Refl(Trivial()), Trivial())),
               Con(873, (Trivial(), Refl(Trivial()))))
        for expr in bad:
            with self.subTest(expr=expr), self.assertRaises(ValueError):
                infer(expr)

    def test_checked_iota_has_typed_endpoints_and_exact_dispatch(self):
        x = Con(863, (Con(862),))
        branch = Lam(Fam(861), 'unit')
        arms = [(862, Trivial()), (863, branch)]
        computed = Ap(branch, Con(862))
        self.assertEqual(checked_iota(x, arms, computed), computed)
        errors = [([(862, Trivial())], computed),
                  (arms + [(863, branch)], computed),
                  (arms + [(999, Trivial())], computed),
                  (arms, Trivial()),
                  ([(862, Trivial()), (863, Trivial())], computed)]
        for badarms, expected in errors:
            with self.subTest(arms=badarms), self.assertRaises(ValueError):
                checked_iota(x, badarms, expected)

    def test_randomized_nested_field_and_termination_models(self):
        rng = Random(86_86_86)
        valid = invalid = 0
        leaf = Con(862)
        for _ in range(5200):
            depth = rng.randrange(0, 18)
            value = leaf
            for _ in range(depth):
                value = Con(863, (value,))
            self.assertEqual(infer(value, 80), Fam(861))
            valid += 1
            mutation = rng.randrange(4)
            if mutation == 0:
                bad = Con(863, (Trivial(),))
            elif mutation == 1:
                bad = Con(863, (value, Trivial()))
            elif mutation == 2:
                bad = Con(999, (value,))
            else:
                bad = Con(863, ())
            with self.assertRaises(ValueError):
                infer(bad)
            invalid += 1
        self.assertEqual((valid, invalid), (5200, 5200))


if __name__ == '__main__':
    unittest.main()
