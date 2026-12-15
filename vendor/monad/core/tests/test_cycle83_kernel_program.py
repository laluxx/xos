"""Cycle 83: Monad-owned atomic kernel-program vertical slice.

Source-contract checks and independent finite-model adversarial challenges.
They do NOT execute Monad definitions or certify Agda metatheory.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
import json
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
MON = ROOT / 'Syntax/Agda/Core'
FILES = {
    'goals': MON / 'Rules/KernelProgramGoals.mon',
    'checking': MON / 'Checkers/KernelProgramChecking.mon',
    'admission': MON / 'Checkers/KernelProgramAdmission.mon',
    'replay': MON / 'Checkers/KernelProgramReplay.mon',
    'evidence': MON / 'Rules/KernelProgramEvidence.mon',
    'examples': MON / 'Checkers/KernelProgramExamples.mon',
}

def source(key):
    return FILES[key].read_text(encoding='utf8')

class MonadSourceContracts(unittest.TestCase):
    def test_six_modules_have_real_implementations(self):
        for key, filename in FILES.items():
            with self.subTest(module=key):
                src = source(key)
                self.assertGreaterEqual(len(src.splitlines()), 85)
                self.assertIn(';;; Code:', src)
                self.assertIn('module Syntax.Agda.Core.', src)
                for forbidden in ('unsafeCoerce', 'postulate ', 'admit ::', '{!!}', 'TODO IMPLEMENT'):
                    self.assertNotIn(forbidden, src)

    def test_goal_judgments_reuse_canonical_core(self):
        src = source('goals')
        for required in ('KernelSignature Σ keys', 'KernelSort kernel Γ A',
                         'CanonicalValue kernel Γ', 'ReplayedKernelIota kernel Γ',
                         'GoalHasConstructor', 'GoalHasCase', 'GoalHasIota',
                         'CheckedGoalBatch', 'GoalsCons'):
            self.assertIn(required, src)
        self.assertNotIn('data SCExpr', src)
        self.assertNotIn('data HasType', src)
        self.assertNotIn('GoalConvert', src)  # never promote untyped ConvRefl

    def test_constructor_and_case_goals_match_original_syntax(self):
        goal = source('goals')
        checker = source('checking')
        self.assertIn('CanonicalValue kernel Γ (Con constructor args) (Global family)', goal)
        self.assertIn('closed-case-family case ≡ family', goal)
        self.assertIn('closed-case-term case ≡ Case scrutinee motive arms', goal)
        self.assertIn('same-scoped term (Con constructor arguments)', checker)
        self.assertIn('same-scoped (closed-case-term checked) (Case scrutinee motive branches)', checker)

    def test_iota_calls_proof_replaying_not_string_matching(self):
        checker = source('checking')
        self.assertIn('replay-raw-iota fuel kernel Γ family scrutinee motive branches', checker)
        self.assertIn('GoalHasIota proof refl refl refl', checker)
        self.assertNotIn('same-id family constructor', checker)
        self.assertNotIn('== True', checker)

    def test_error_locations_are_precise_and_total(self):
        src = source('checking')
        self.assertIn('GoalAt Z err', src)
        self.assertIn('GoalAt (S position) err', src)
        self.assertIn('check-kernel-goals fuel kernel Γ rest', src)
        self.assertIn('GoalFuelExhausted', src)

    def test_context_is_checked_in_admitted_signature(self):
        src = source('admission')
        for required in ('check-program-context fuel kernel Γ',
                         'check-kernel-sort fuel kernel Γ A',
                         'KernelContextExtend previous formed',
                         'ContextTypeRejected (context-length Γ) err'):
            self.assertIn(required, src)

    def test_atomic_admission_then_context_then_goals(self):
        src = source('admission')
        admission = src.index('admit-kernel-batch fuel (start-kernel checked) requests')
        context = src.index('check-program-context fuel kernel Γ', admission)
        goals = src.index('check-kernel-goals fuel kernel Γ goals', context)
        commit = src.index('CommittedProgram requests goals keys kernel', goals)
        self.assertLess(admission, context)
        self.assertLess(context, goals)
        self.assertLess(goals, commit)
        self.assertIn('DeclarationFailed', src)
        self.assertIn('ContextFailed', src)
        self.assertIn('GoalFailed', src)

    def test_raw_replay_starts_at_real_global_certification(self):
        src = source('replay')
        self.assertIn('certify fuel Σ', src)
        self.assertIn('check-kernel-program fuel checked Γ program', src)
        self.assertIn('replay-raw-kernel-program fuel (signature-of checked)', src)
        self.assertNotIn('deserialize-proof', src)

    def test_compiler_handoff_projections_keep_typing(self):
        src = source('evidence')
        for required in ('KernelHasType kernel Γ source A',
                         'KernelHasType kernel Γ target A',
                         'KernelConverts kernel Γ source target',
                         'goal-judgment', 'judgments-of', 'HasIotaEquality'):
            self.assertIn(required, src)
        self.assertNotIn('Bool → KernelHasType', src)

    def test_fixture_has_4_positive_and_4_adversarial_goals(self):
        src = source('examples')
        for required in ('GoalSort (Global 831) DCZero',
                         'GoalConstructor 831 833', 'GoalCase 831',
                         'GoalIota 831', 'example-wrong-target',
                         'example-missing-case-branch',
                         'example-foreign-constructor', 'example-wrong-universe'):
            self.assertIn(required, src)

    def test_module_import_graph_is_closed(self):
        sys.path.insert(0, str(ROOT / 'tools'))
        from cycle81_core_audit import inspect
        report = inspect(ROOT)
        self.assertEqual(report['missing_edge_count'], 0)
        self.assertGreaterEqual(report['modules'], 300)

    def test_native_gate_has_explicit_blocked_exit(self):
        src = (ROOT / 'tests/run_cycle83_monadc.sh').read_text()
        self.assertIn('exit 2', src)
        self.assertIn('monadc', src)
        self.assertIn('BLOCKED', src)


# Finite independent model: challenges key invariants, not an alternate kernel.
class Rejected(ValueError):
    def __init__(self, phase, index, reason):
        super().__init__(f'{phase}[{index}]: {reason}')
        self.phase, self.index, self.reason = phase, index, reason

@dataclass(frozen=True)
class Definition:
    name: int
    valid_type: bool = True
    valid_body: bool = True

@dataclass(frozen=True)
class Family:
    owner: int
    module: int
    constructors: tuple[int, ...]

    @property
    def names(self):
        return (self.owner, self.module, *self.constructors)

@dataclass(frozen=True)
class Goal:
    kind: str
    owner: int
    constructor: int | None = None
    scrutinee: object = None
    branches: tuple[int, ...] = ()
    claimed_source: object = None
    claimed_target: object = None
    claimed_type: object = None


def independent_program(globals_, families, goals, *, fuel=16, context=()):
    if fuel <= 0:
        raise Rejected('global', 0, 'fuel')
    occupied = set()
    for i, definition in enumerate(globals_):
        if definition.name in occupied:
            raise Rejected('global', i, 'duplicate')
        if not definition.valid_type or not definition.valid_body:
            raise Rejected('global', i, 'ill-typed')
        occupied.add(definition.name)
    admitted = {}
    for i, family in enumerate(families):
        if len(set(family.names)) != len(family.names):
            raise Rejected('declaration', i, 'duplicate inside family')
        if occupied.intersection(family.names):
            raise Rejected('declaration', i, 'nominal collision')
        occupied.update(family.names)
        admitted[family.owner] = family
    for i, binder in enumerate(context):
        if binder not in admitted and binder != 'Unit':
            raise Rejected('context', i, 'unknown family')
    verified = []
    for i, goal in enumerate(goals):
        if i >= fuel:
            raise Rejected('goal', i, 'fuel')
        family = admitted.get(goal.owner)
        if family is None:
            raise Rejected('goal', i, 'unknown owner')
        if goal.kind == 'constructor':
            if goal.constructor not in family.constructors:
                raise Rejected('goal', i, 'foreign constructor')
            typ = ('Global', family.owner)
            term = ('Con', goal.constructor, ())
            if (goal.claimed_source, goal.claimed_type) != (term, typ):
                raise Rejected('goal', i, 'wrong constructor endpoints')
            verified.append(('typed', term, typ))
        elif goal.kind in ('case', 'iota'):
            if goal.constructor not in family.constructors:
                raise Rejected('goal', i, 'wrong constructor owner')
            if len(goal.branches) != len(set(goal.branches)) or set(goal.branches) != set(family.constructors):
                raise Rejected('goal', i, 'nonexact branch inventory')
            scrutinee = ('Con', goal.constructor, ())
            source = ('Case', family.owner, scrutinee, goal.branches)
            target = ('Unit-value',)
            typ = ('Unit',)
            if goal.scrutinee != scrutinee:
                raise Rejected('goal', i, 'invalid scrutinee')
            if (goal.claimed_source, goal.claimed_type) != (source, typ):
                raise Rejected('goal', i, 'wrong source or motive type')
            if goal.kind == 'iota' and goal.claimed_target != target:
                raise Rejected('goal', i, 'wrong typed reduct')
            verified.append(('typed-iota' if goal.kind == 'iota' else 'typed-case', source, target, typ))
        else:
            raise Rejected('goal', i, 'unsupported')
    return tuple(verified)


class IndependentTransactionModel(unittest.TestCase):
    def setUp(self):
        self.family = Family(831, 832, (833, 834))
        self.con = Goal('constructor', 831, 833,
                        claimed_source=('Con', 833, ()), claimed_type=('Global', 831))
        self.case = Goal('iota', 831, 833, ('Con', 833, ()), (833, 834),
                         ('Case', 831, ('Con', 833, ()), (833, 834)),
                         ('Unit-value',), ('Unit',))

    def reject(self, phase, definitions=(), families=None, goals=None, context=(), fuel=16):
        if families is None:
            families = [self.family]
        if goals is None:
            goals = [self.con, self.case]
        with self.assertRaises(Rejected) as err:
            independent_program(definitions, families, goals, fuel=fuel, context=context)
        self.assertEqual(err.exception.phase, phase)

    def test_complete_program_accepts_constructor_and_iota(self):
        verified = independent_program([], [self.family], [self.con, self.case], context=('Unit', 831))
        self.assertEqual(len(verified), 2)
        self.assertEqual(verified[1][0], 'typed-iota')

    def test_no_declarations_cannot_claim_family_authority(self):
        self.reject('goal', families=[])

    def test_global_name_cannot_be_overwritten_by_constructor(self):
        self.reject('declaration', definitions=[Definition(833)])

    def test_global_name_cannot_be_overwritten_by_module(self):
        self.reject('declaration', definitions=[Definition(832)])

    def test_global_body_must_be_certified_before_data(self):
        self.reject('global', definitions=[Definition(10, valid_body=False)])

    def test_repeated_global_name_is_rejected(self):
        self.reject('global', definitions=[Definition(1), Definition(1)])

    def test_intrafamily_identifier_collision(self):
        self.reject('declaration', families=[Family(831, 832, (832,))])

    def test_collision_across_family_members(self):
        self.reject('declaration', families=[self.family, Family(842, 843, (833,))])

    def test_context_validation_uses_admitted_families(self):
        self.reject('context', context=(999,))

    def test_wrong_constructor_head_rejected(self):
        self.reject('goal', goals=[Goal('constructor', 831, 999,
                           claimed_source=('Con', 999, ()), claimed_type=('Global', 831))])

    def test_constructor_type_cannot_be_forged(self):
        self.reject('goal', goals=[Goal('constructor', 831, 833,
                           claimed_source=('Con', 833, ()), claimed_type=('Global', 999))])

    def test_missing_case_branch_rejected(self):
        self.reject('goal', goals=[Goal('iota', 831, 833, ('Con', 833, ()), (833,),
                           self.case.claimed_source, self.case.claimed_target, self.case.claimed_type)])

    def test_duplicate_case_branch_rejected(self):
        self.reject('goal', goals=[Goal('iota', 831, 833, ('Con', 833, ()), (833, 833),
                           self.case.claimed_source, self.case.claimed_target, self.case.claimed_type)])

    def test_foreign_case_branch_rejected(self):
        self.reject('goal', goals=[Goal('iota', 831, 833, ('Con', 833, ()), (833, 999),
                           self.case.claimed_source, self.case.claimed_target, self.case.claimed_type)])

    def test_tampered_iota_target_rejected(self):
        self.reject('goal', goals=[Goal('iota', 831, 833, ('Con', 833, ()), (833, 834),
                           self.case.claimed_source, ('bad',), self.case.claimed_type)])

    def test_tampered_iota_type_rejected(self):
        self.reject('goal', goals=[Goal('iota', 831, 833, ('Con', 833, ()), (833, 834),
                           self.case.claimed_source, self.case.claimed_target, ('Global', 831))])

    def test_wrong_source_rejected(self):
        self.reject('goal', goals=[Goal('iota', 831, 833, ('Con', 833, ()), (833, 834),
                           ('bad',), self.case.claimed_target, self.case.claimed_type)])

    def test_later_failed_goal_rejects_entire_batch(self):
        self.reject('goal', goals=[self.con, self.case, Goal('unexpected', 831)])

    def test_goal_fuel_exhaustion_fails(self):
        self.reject('goal', goals=[self.con, self.case], fuel=1)

    def test_many_distinct_programs(self):
        for base in range(900, 1200, 3):
            f = Family(base, base + 1, (base + 2,))
            g = Goal('constructor', base, base + 2,
                     claimed_source=('Con', base + 2, ()), claimed_type=('Global', base))
            with self.subTest(base=base):
                self.assertEqual(len(independent_program([], [f], [g])), 1)

if __name__ == '__main__':
    unittest.main()
