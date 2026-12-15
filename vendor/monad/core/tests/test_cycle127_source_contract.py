"""Source/provenance audit of Cycle 127. This DOES NOT compile Monad."""
from __future__ import annotations
import json
from pathlib import Path
import re
import unittest

CORE = Path(__file__).resolve().parents[1]


def load(path: str) -> str:
    return (CORE / path).read_text(encoding='utf-8')


class Cycle127SourceContract(unittest.TestCase):
    def test_replay_uses_only_original_term_context_substitution_grammar(self):
        for path in ('Rules/KernelSingletonReplay.mon', 'Checkers/KernelSingletonReplay.mon'):
            code = load('Syntax/Agda/Core/' + path)
            for name in ('Syntax.Term', 'Syntax.Context', 'Syntax.Substitute',
                         'Syntax.KernelSignature', 'KernelSingletonContraction'):
                self.assertIn(name, code)
            self.assertNotRegex(code, r'(?m)^\s*(?:data|type)\s+(?:SCExpr|Term|Context|CMSubstitution)\b')

    def test_raw_claim_is_indexed_by_exact_original_kernel(self):
        code = load('Syntax/Agda/Core/Rules/KernelSingletonReplay.mon')
        self.assertIn('KernelSignature Σ keys', code)
        self.assertIn('KernelSingletonContraction kernel Γ A t C base', code)
        self.assertIn('candidate collapse expand claimedLaw claimedJ claimedTransport', code)

    def test_all_six_original_source_agreements_are_required(self):
        code = load('Syntax/Agda/Core/Rules/KernelSingletonReplay.mon')
        required = ('candidate ≡ singleton-source Γ A t',
                    'collapse ≡ singleton-collapse n A t',
                    'expand ≡ singleton-expand n',
                    'claimedLaw ≡ singleton-law n A t',
                    'claimedJ ≡ singleton-J-witness n A t',
                    'claimedTransport ≡ singleton-transport n A t C base')
        for obligation in required:
            with self.subTest(obligation=obligation):
                self.assertIn(obligation, code)

    def test_exact_source_checks_precede_native_reconstruction(self):
        code = load('Syntax/Agda/Core/Checkers/KernelSingletonReplay.mon')
        checkpoints = ('same-raw-context candidate', 'same-raw-substitution collapse',
                       'same-raw-substitution expand', 'same-scoped claimedLaw',
                       'same-scoped claimedJ', 'same-scoped claimedTransport',
                       'check-singleton-contraction fuel kernel Γ A t C base')
        positions = [code.find(x) for x in checkpoints]
        self.assertTrue(all(x >= 0 for x in positions))
        self.assertEqual(positions, sorted(positions))

    def test_no_equality_reflection_K_UIP_or_unsafe_constructor(self):
        code = load('Syntax/Agda/Core/Checkers/KernelSingletonReplay.mon')
        self.assertNotIn('KernelConverts ', code)
        self.assertNotIn('Postulate ', code)
        self.assertNotIn('Unsafe ', code)
        self.assertNotRegex(code, r'(?m)^\s*(?:K|UIP)\s*:')

    def test_every_mismatch_has_a_distinct_error(self):
        code = load('Syntax/Agda/Core/Checkers/KernelSingletonReplay.mon')
        for name in ('ReplayFuelExhausted', 'ReplaySourceMismatch',
                     'ReplayCollapseMismatch', 'ReplayExpansionMismatch',
                     'ReplayLawMismatch', 'ReplayJMotiveMismatch',
                     'ReplayTransportMismatch', 'ReplayNativeRejected'):
            self.assertGreaterEqual(code.count(name), 2, name)

    def test_replay_preserves_native_contraction_receipt(self):
        code = load('Syntax/Agda/Core/Rules/KernelSingletonReplay.mon')
        self.assertIn('replayed-contraction', code)
        self.assertIn('SingletonReplayChecked _ _ _ _ _ _ receipt', code)
        self.assertIn('KernelSingletonContraction kernel Γ A t C base', code)

    def test_raw_program_goal_is_exhaustive_in_dispatch_and_evidence(self):
        paths = [f'Syntax/Agda/Core/{p}' for p in
                 ('Rules/KernelProgramGoals.mon', 'Rules/KernelProgramEvidence.mon',
                  'Checkers/KernelProgramChecking.mon')]
        all_sources = [load(path) for path in paths]
        for src in all_sources:
            self.assertIn('GoalSingletonReplay', src)
        self.assertIn('GoalHasSingletonReplay proof', all_sources[2])
        self.assertIn('replay-singleton-contraction', all_sources[2])
        self.assertIn('HasSingletonReplay A t C base', all_sources[1])

    def test_new_canary_assertions_are_authored_not_python_assertions(self):
        source = load('Syntax/Agda/Core/Checkers/KernelSingletonReplayCanaries.mon')
        count = len(re.findall(r'^\s+assert-eq\b', source, flags=re.M))
        self.assertEqual(count, 35)
        self.assertIn('inspect-kernel-work', source)
        self.assertIn('raw-replay-two?', source)
        self.assertIn('native-error?', source)
        self.assertIn('wrong-orientation', source)

    def test_agda_model_is_safe_without_K(self):
        src = load('proofs/Cycle127/SingletonReplay.agda')
        self.assertIn('{-# OPTIONS --safe --without-K #-}', src)
        self.assertIn('J-right x P base .x refl', src)
        self.assertIn('source-inverse t s', src)
        self.assertIn('transport-continuation t C base s', src)
        self.assertNotRegex(src, r'(?m)^\s*(?:postulate|{-#\s*TERMINATING|{-#\s*NON_TERMINATING)\b')

    def test_lean_reference_does_not_grant_uip_to_monad(self):
        code = load('proofs/Cycle127/SingletonReplay.lean')
        self.assertIn('proof-irrelevant Prop', code)
        self.assertIn('Eq.rec', code)
        self.assertIn('source_inverse', code)

    def test_tuple_module_uses_native_tuple_not_parallel_datatype(self):
        code = load('prelude/Data/Tuple.mon')
        self.assertIn('module Data.Tuple', code)
        self.assertIn('define fst', code)
        self.assertIn('define snd', code)
        self.assertIn('define map-pair', code)
        self.assertNotRegex(code, r'(?m)^\s*data\s+(?:Tuple|Pair)')

    def test_closure_manifest_has_exact_entry(self):
        for entry, path in (
            ('Syntax.Agda.Core.Checkers.KernelSingletonReplay',
             'build/test/cycle127/replay-closure.json'),
            ('Syntax.Agda.Core.Checkers.KernelSingletonReplayCanaries',
             'build/test/cycle127/replay-canaries-closure.json'),
            ('Syntax.Agda.Core.Checkers.KernelSingletonContractionCanaries',
             'build/test/cycle127/singleton-closure.json'),
        ):
            manifest = json.loads(load(path))
            self.assertEqual(manifest['entry'], entry)
            self.assertGreater(manifest['count'], 80)
            self.assertEqual(manifest['modules'][-1]['module'], entry)

    def test_no_authoritative_kernel_rewrite_in_delta(self):
        from os.path import isfile
        self.assertTrue(isfile(CORE / 'Syntax/Agda/Core/Rules/KernelCaseTyping.mon'))
        self.assertTrue(isfile(CORE / 'Syntax/Agda/Core/Rules/KernelConversion.mon'))
        src = load('Syntax/Agda/Core/Rules/KernelSingletonReplay.mon')
        self.assertNotRegex(src, r'(?m)^\s*KernelHasType\s*:')

    def test_documentation_has_execution_boundary(self):
        src = load('docs/Cycle127-Native-Singleton-Replay-and-Closure.org')
        self.assertIn('zero', src.lower())
        self.assertIn('Monad', src)
        self.assertIn('Agda', src)
        self.assertIn('Lean', src)


if __name__ == '__main__':
    unittest.main()
