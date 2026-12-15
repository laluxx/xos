"""Missing kernel source and evidence boundaries; these tests do not typecheck Monad."""
from pathlib import Path
import re
import sys
import unittest
CORE=Path(__file__).resolve().parents[1]
K=CORE/'Syntax/Agda/Core'
sys.path.insert(0,str(CORE/'tools'))
from cycle101_bootstrap_closure import closure

class PreservationClosure(unittest.TestCase):
    def test_original_program_and_converted_lambda_closures_are_complete(self):
        for name in ('Rules.KernelProgramGoals','Checkers.KernelConvertedLambdaCanaries'):
            graph=closure(CORE,'Syntax.Agda.Core.'+name)
            self.assertGreater(graph['count'],100)

    def test_typed_substitution_retains_map_source_and_exact_target(self):
        text=(K/'Rules/KernelSubstitutionJudgments.mon').read_text()
        for premise in ('KernelTypedMap kernel Γ Δ σ','KernelHasType kernel Γ t A',
            'KernelHasType kernel Δ (reindex σ t) (reindex σ A)',
            'reindex σ t ≡ result','reindex σ A ≡ B'):
            self.assertIn(premise,text)
        checker=(K/'Checkers/KernelSubstitutionChecking.mon').read_text()
        for step in ('check-preserved-typing','same-scoped (reindex σ t) result',
                     'same-scoped (reindex σ A) B'):
            self.assertIn(step,checker)

    def test_low_iota_preservation_cannot_depend_on_native_checker(self):
        text=(K/'Reduce/KernelIotaPreservation.mon').read_text()
        for step in ('step-kernel-iota case','check-proof fuel (kernel-globals kernel)',
                     'closed-case-term case ≡ kernel-iota-source step',
                     'HasType Σ Γ (kernel-iota-target step) (closed-case-type case)'):
            self.assertIn(step,text)
        self.assertNotIn('import Syntax.Agda.Core.Checkers.KernelBidirectional',text)

    def test_interchange_keeps_single_and_double_binder_equations(self):
        text=(K/'Rules/KernelInterchangeLaws.mon').read_text()
        for rule in ('MotiveInterchange','DoubleMotiveInterchange','CaseInterchange',
                     'ConstructorInterchange','BranchGoalInterchange','TermCompositionInterchange'):
            self.assertIn(rule,text)
        self.assertIn('instantiate²',text)
        self.assertIn('reindex (lift² σ) Q',text)

    def test_trace_naturality_checks_both_traces(self):
        text=(K/'Checkers/KernelInductiveTraceAction.mon').read_text()
        self.assertGreaterEqual(text.count('replay-exact-head-trace fuel kernel'),2)
        self.assertIn('(reindex σ source) (reindex σ target) (reindex σ A)',text)
        self.assertIn('check-typed-map fuel kernel Γ Δ σ',text)
        self.assertIn('same-scoped (reindex σ target) expected',text)

    def test_bootstrap_replay_requires_operational_step_typings_and_conversion(self):
        rules=(K/'Rules/BootstrapTypedPreservation.mon').read_text()
        for premise in ('BootstrapHeadStep source target','KernelHasType kernel Γ source A',
                        'KernelHasType kernel Γ target A','KernelConverts kernel Γ source target'):
            self.assertIn(premise,rules)
        checker=(K/'Checkers/KernelBootstrapPreservation.mon').read_text()
        for step in ('head-candidate source','public-synth-native','step-evidence',
                     'same-scoped operational target','check-native-term'):
            self.assertIn(step,checker)

    def test_substitution_public_api_matches_existing_two_map_callers(self):
        text=(K/'Syntax/Substitute.mon').read_text()
        self.assertIn('compose : Sub n m → Sub m k → Sub n k',text)
        self.assertIn('lift² : Sub n m → Sub (S (S n)) (S (S m))',text)
        self.assertIn('instantiate² :',text)
        self.assertIn('empty-renaming : (n : Nat) → Ren 0 n',text)


class AuthoredReplayCoverage(unittest.TestCase):
    def test_authored_suite_has_twenty_three_actual_assertions(self):
        text=(K/'Checkers/KernelPreservationClosureCanaries.mon').read_text()
        self.assertEqual(len(re.findall(r'^  assert-eq ',text,re.M)),23)
        for operation in ('replay-exact-substitution','replay-exact-case-interchange',
            'replay-exact-inductive-action','replay-exact-inductive-trace',
            'replay-exact-J-transport','replay-bootstrap-one'):
            self.assertIn(operation,text)
        self.assertIn('KernelPreservationClosureSuitePassed',text)

    def test_historical_action_goal_no_longer_claims_universal_derivation_transform(self):
        text=(K/'Rules/KernelProgramGoals.mon').read_text()
        self.assertIn('concrete replay',text)

class RuntimeIndexRegression(unittest.TestCase):
    def test_composition_does_not_read_erased_scope_indices_as_values(self):
        wrapper=(K/'Syntax/Substitute.mon').read_text()
        self.assertIn('compose sigma tau = compose-substitutions sigma tau',wrapper)
        canonical=(CORE/'Logic/Derivation/ContextMorphisms.mon').read_text()
        self.assertIn('compose-substitutions CMEmptySubstitution _ = CMEmptySubstitution',canonical)
        self.assertIn('compose-substitution _ _ _ sigma tau = compose-substitutions sigma tau',canonical)

class WeakeningCaptureRegression(unittest.TestCase):
    def test_weakening_uses_the_canonical_binder_aware_variable_action(self):
        text=(CORE/'Logic/Derivation/ContextMorphisms.mon').read_text()
        self.assertIn('weaken-expression _ term = rename-with raise-variable term',text)
        self.assertIn('rename-expression rho term = rename-with (lookup-renaming rho) term',text)
        self.assertIn('lift-variable-action _ FZ = FZ',text)
        self.assertIn('lift-variable-action action (FS i) = FS (action i)',text)
        self.assertIn('rename-with (lift-variable-action (lift-variable-action action)) motive',text)
        self.assertIn('CMConsSubstitution (rename-with raise-variable image) (shift-substitution rest)',text)
        self.assertNotIn('(weaken-expression image)',text)
        self.assertIn('raise-variable i = FS i',text)

class SourceInventoryRegression(unittest.TestCase):
    def test_editor_locks_are_not_source_modules(self):
        import tempfile
        from cycle101_bootstrap_closure import discover
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory)
            (root/'Real.mon').write_text('module Real where\n')
            (root/'.#Locked.mon').symlink_to('editor-owner-does-not-exist')
            (root/'.scratch.mon').write_text('module Real where\n')
            files,imports,duplicates=discover(root)
            self.assertEqual(set(files),{'Real'})
            self.assertEqual(duplicates,[])

class NativeFoundationCoverage(unittest.TestCase):
    def test_canonical_morphism_module_contains_executable_capture_regressions(self):
        text=(CORE/'Logic/Derivation/ContextMorphisms.mon').read_text()
        self.assertEqual(len(re.findall(r'^  assert-eq ',text,re.M)),4)

class NativeListSpineRegression(unittest.TestCase):
    def test_runtime_field_traversal_uses_the_canonical_list_spine(self):
        text=(CORE/'Logic/Derivation/ContextMorphisms.mon').read_text()
        self.assertIn('substitute-fields σ [(id, x)|xs]',text)
        self.assertIn('rename-fields-with action [(id, term)|rest]',text)

if __name__=='__main__':unittest.main()
