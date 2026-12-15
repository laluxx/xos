"""Cycle 84: typed conversion from raw source, with a conservative native gate.

Source contracts and an independently coded finite adversarial model. These
DO NOT compile Monad, mechanically prove its rules, or imply Agda parity.
"""
from __future__ import annotations

from dataclasses import dataclass
from pathlib import Path
from random import Random
import subprocess
import sys
import unittest

ROOT = Path(__file__).resolve().parents[1]
MON = ROOT / 'Syntax/Agda/Core'
MODULES = {
    'rules': MON / 'Rules/TypedConversionRequests.mon',
    'evidence': MON / 'Checkers/KernelTermEvidence.mon',
    'replay': MON / 'Checkers/TypedConversionReplay.mon',
    'handoff': MON / 'Checkers/KernelTypedHandoff.mon',
    'examples': MON / 'Checkers/KernelTypedExamples.mon',
}


def source(name: str) -> str:
    return MODULES[name].read_text(encoding='utf-8')


class SourceContract(unittest.TestCase):
    def test_actual_monad_modules(self):
        for name, path in MODULES.items():
            with self.subTest(name=name):
                src = source(name)
                self.assertGreaterEqual(len(src.splitlines()), 95)
                self.assertIn(';;; Code:', src)
                self.assertIn('module Syntax.Agda.Core.', src)
                for forbidden in ('unsafeCoerce', 'postulate ', 'TODO IMPLEMENT', '{!!}', 'axiom '):
                    self.assertNotIn(forbidden, src)

    def test_no_second_term_or_typechecker(self):
        for name in MODULES:
            src = source(name)
            self.assertNotIn('data SCExpr', src)
            self.assertNotIn('data KernelHasType ::', src)
        self.assertIn('CertifiedTermRecipe kernel Γ', source('rules'))
        self.assertIn('Term n', source('rules'))
        self.assertIn('CheckedTypedTranscript kernel Γ', source('rules'))

    def test_original_term_checkers_construct_evidence(self):
        src = source('evidence')
        for phrase in ('check-proof fuel (kernel-globals kernel) Γ term A',
                       'check-canonical-value fuel kernel Γ family constructor args',
                       'check-closed-eliminator fuel kernel Γ family scrutinee motive branches',
                       'same-identifier (closed-case-family checked) family',
                       'same-scoped T (Global family)', 'Just refl'):
            self.assertIn(phrase, src)
        self.assertNotIn('Bool → HasType', src)

    def test_typed_steps_not_untyped_trace(self):
        src = source('rules')
        for phrase in ('CertifiedTypedStep kernel Γ source A',
                       'KernelHasType kernel Γ source A',
                       'KernelHasType kernel Γ target A',
                       'ReplayedKernelIota kernel Γ source target A',
                       'CertifiedTypedSteps kernel Γ',
                       'StepsNext', 'transcript-target-typing', 'transcript-equality'):
            self.assertIn(phrase, src)
        self.assertNotIn('data Converts', src)

    def test_replay_validates_every_step_and_final_endpoint(self):
        src = source('replay')
        for phrase in ('replay-raw-iota fuel kernel Γ family scrutinee motive branches',
                       'check-old-kernel-conversion fuel kernel Γ source target',
                       'check-kernel-term-recipe fuel kernel Γ recipe',
                       'same-scoped T A', 'same-scoped recovered source',
                       'same-scoped recovered-A A', 'same-scoped finished target',
                       'StepsNext witness remainder',
                       'TraceInstructionAt (S offset) err'):
            self.assertIn(phrase, src)
        self.assertNotIn('Right (TypedTraceAccepted', src)

    def test_program_admission_is_atomic_and_typed(self):
        goals = (MON / 'Rules/KernelProgramGoals.mon').read_text()
        checking = (MON / 'Checkers/KernelProgramChecking.mon').read_text()
        handoff = (MON / 'Rules/KernelProgramEvidence.mon').read_text()
        self.assertIn('GoalTypedTrace', goals)
        self.assertIn('GoalHasTypedTrace', goals)
        self.assertIn('replay-exact-typed-trace fuel kernel Γ initial instructions source target A', checking)
        self.assertIn('GoalTypedTraceRejected', checking)
        self.assertIn('HasTypedConversion source target A', handoff)
        self.assertIn('transcript-source-typing trace', handoff)
        self.assertIn('transcript-target-typing trace', handoff)
        self.assertIn('transcript-equality trace', handoff)

    def test_handoff_replays_raw_signature(self):
        src = source('handoff')
        for phrase in ('replay-raw-kernel-program fuel Σ Γ program',
                       'prepare-kernel-work certificate',
                       'CheckedGoalBatch kernel Γ goals',
                       'KernelJudgment kernel Γ',
                       'work-from-goals goals checked'):
            self.assertIn(phrase, src)

    def test_eight_adversarial_monad_examples(self):
        src = source('examples')
        for name in ('wrong-source', 'wrong-target', 'wrong-type', 'wrong-family',
                     'ill-typed-middle', 'missing-branch', 'forged-reflexivity',
                     'empty-rewrite-wrong-target'):
            self.assertIn('example-typed-' + name, src)
        self.assertIn('example-extended-program', src)
        self.assertIn('GoalIota 831', src)
        self.assertIn('GoalTypedTrace', src)

    def test_import_closure(self):
        sys.path.insert(0, str(ROOT / 'tools'))
        from cycle81_core_audit import inspect
        report = inspect(ROOT)
        self.assertEqual(report['missing_edge_count'], 0, report)

    def test_native_gate_fails_closed_without_compiler(self):
        script = (ROOT / 'tests/run_cycle84_monadc.sh').read_text()
        self.assertIn('command -v monadc', script)
        self.assertIn('MONAD_CYCLE84_NATIVE_DRIVER', script)
        self.assertIn('exit 2', script)
        self.assertIn('BLOCKED', script)


@dataclass(frozen=True)
class Term:
    kind: str
    args: tuple = ()


UNIT = Term('Unit')
STAR = Term('star')
CON = Term('con', (833,))
CASE = Term('case', (831, CON, (833, 834)))
FOREIGN = Term('con', (999,))
FAMILY = Term('family', (831,))


class BadTrace(Exception):
    def __init__(self, position: int, reason: str):
        self.position, self.reason = position, reason
        super().__init__(f'{position}: {reason}')


def independent_typed_transcript(start_recipe, steps, claimed_start, claimed_end,
                                 claimed_type, *, fuel=20, families=None):
    """A tiny finite semantics for adversarial *properties*, not a Monad parser."""
    if families is None:
        families = {831: (833, 834)}

    def check(recipe, at):
        kind, term, typ = recipe
        if kind == 'old':
            if (term, typ) != (STAR, UNIT):
                raise BadTrace(at, 'untypable ordinary endpoint')
            return term, typ
        if kind == 'con':
            if term.kind != 'con' or term.args[0] not in families.get(831, ()) or typ != FAMILY:
                raise BadTrace(at, 'foreign or mistyped constructor')
            return term, typ
        if kind == 'case':
            if term != CASE or typ != UNIT or 831 not in families:
                raise BadTrace(at, 'missing or invalid case inventory')
            if tuple(families[831]) != term.args[2]:
                raise BadTrace(at, 'missing or reordered branches')
            return term, typ
        raise BadTrace(at, 'unsupported recipe')

    current, A = check(start_recipe, -1)
    if (current, A) != (claimed_start, claimed_type):
        raise BadTrace(-1, 'forged starting endpoint')
    for i, (mode, family, target_recipe) in enumerate(steps):
        if i >= fuel:
            raise BadTrace(i, 'fuel')
        target, T = check(target_recipe, i)
        if A != T:
            raise BadTrace(i, 'intermediate type changed')
        if mode == 'iota':
            if family != 831 or current != CASE or target != STAR:
                raise BadTrace(i, 'invalid iota owner or endpoint')
        elif mode == 'ordinary':
            if current != target:
                raise BadTrace(i, 'unjustified ordinary equality')
        else:
            raise BadTrace(i, 'unknown reduction rule')
        current = target
    if current != claimed_end:
        raise BadTrace(len(steps), 'forged final endpoint')
    return current, A


GOOD = ('case', CASE, UNIT)
GOOD_STEPS = [('iota', 831, ('old', STAR, UNIT)),
              ('ordinary', None, ('old', STAR, UNIT))]


class IndependentFiniteChallenges(unittest.TestCase):
    def test_valid_two_step_and_zero_step(self):
        self.assertEqual(independent_typed_transcript(GOOD, GOOD_STEPS, CASE, STAR, UNIT), (STAR, UNIT))
        self.assertEqual(independent_typed_transcript(('old', STAR, UNIT), [], STAR, STAR, UNIT), (STAR, UNIT))

    def test_wrong_start_target_type_and_intermediate(self):
        cases = [
            (GOOD, GOOD_STEPS, STAR, STAR, UNIT),
            (GOOD, GOOD_STEPS, CASE, CASE, UNIT),
            (GOOD, GOOD_STEPS, CASE, STAR, FAMILY),
            (GOOD, [('iota', 831, ('old', STAR, FAMILY))], CASE, STAR, UNIT),
            (GOOD, [('ordinary', None, ('old', STAR, UNIT))], CASE, STAR, UNIT),
            (GOOD, [('iota', 832, ('old', STAR, UNIT))], CASE, STAR, UNIT),
            (('con', FOREIGN, FAMILY), [], FOREIGN, FOREIGN, FAMILY),
            (('case', CASE, UNIT), [('iota', 831, ('con', CON, FAMILY))], CASE, CON, UNIT),
        ]
        for c in cases:
            with self.subTest(c=c), self.assertRaises(BadTrace):
                independent_typed_transcript(*c)

    def test_missing_branch_and_fuel(self):
        with self.assertRaises(BadTrace):
            independent_typed_transcript(GOOD, GOOD_STEPS, CASE, STAR, UNIT,
                                         families={831: (833,)})
        with self.assertRaises(BadTrace):
            independent_typed_transcript(GOOD, GOOD_STEPS, CASE, STAR, UNIT, fuel=1)

    def test_3000_seeded_mutation_challenges(self):
        random = Random(84)
        outcomes = []
        for _ in range(3000):
            variant = random.randrange(10)
            start, steps, src, dst, typ = GOOD, list(GOOD_STEPS), CASE, STAR, UNIT
            if variant == 0:
                src = STAR
            elif variant == 1:
                dst = CASE
            elif variant == 2:
                typ = FAMILY
            elif variant == 3:
                steps[0] = ('iota', 834, steps[0][2])
            elif variant == 4:
                steps[0] = ('ordinary', None, steps[0][2])
            elif variant == 5:
                steps[1] = ('ordinary', None, ('con', CON, FAMILY))
            elif variant == 6:
                steps[1] = ('ordinary', None, ('old', STAR, FAMILY))
            elif variant == 7:
                start = ('con', FOREIGN, FAMILY)
            elif variant == 8:
                steps[1] = ('iota', 831, ('old', STAR, UNIT))
            # Variant 9 preserves the valid trace.
            try:
                independent_typed_transcript(start, steps, src, dst, typ)
                outcomes.append(True)
            except BadTrace:
                outcomes.append(False)
            self.assertEqual(outcomes[-1], variant == 9)
        self.assertEqual(len(outcomes), 3000)


if __name__ == '__main__':
    unittest.main()
