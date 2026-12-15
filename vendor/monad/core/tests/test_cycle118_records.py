"""Original-kernel record contracts; these checks do not execute Monad."""
from pathlib import Path
import re
import json
import subprocess
import tempfile
import sys
import unittest
CORE=Path(__file__).resolve().parents[1]
K=CORE/'Syntax/Agda/Core'
sys.path.insert(0,str(CORE/'tools'))
from cycle101_bootstrap_closure import closure, bytes_for

class RecordContracts(unittest.TestCase):
    def test_admission_bounds_each_original_field_universe(self):
        text=(K/'Rules/RecordFormation.mon').read_text()
        self.assertIn('data RecordLevelBound',text)
        self.assertIn('LevelValue ℓ a',text)
        self.assertIn('LevelValue level b',text)
        self.assertIn('RecordNatBelow a b',text)
        self.assertIn('BoundedRecordFields Σ Empty fields level',text)
        self.assertIn('check-bounded-record-fields fuel checked Empty fields level',text)

    def test_original_native_typing_covers_family_value_projection(self):
        text=(K/'Rules/KernelCaseTyping.mon').read_text()
        for name in ('KRecordFamily','KRecordValue','KRecordProjection','KernelRecordValues'):
            self.assertIn(name,text)
        self.assertIn('RecordMember kernel (RecordBody id mid name ctor level fields)',text)
        self.assertIn('RecordProjectionType (open-record-fields n fields) receiver field A',text)
        self.assertIn('(instantiate-record-fields n value rest)',text)

    def test_native_checker_checks_every_field_in_original_order(self):
        text=(K/'Checkers/KernelBidirectional.mon').read_text()
        self.assertIn('check-native-record-values',text)
        self.assertIn('check-native fuel kernel Γ valid value (parameter-type p)',text)
        self.assertIn('instantiate-record-fields n value rest',text)
        self.assertIn('lookup-kernel-record kernel id',text)
        self.assertIn('find-record-projection fuel',text)
        self.assertIn('NativeRecordWrongField',text)

    def test_named_projection_congruence_is_in_the_general_converter(self):
        rules=(K/'Rules/KernelDefinitionalEquality.mon').read_text()
        checker=(K/'Checkers/KernelDefinitionalChecking.mon').read_text()
        for projection in ('source','target','converts'):
            self.assertIn(f'definitional-{projection} (KDNamedProjection',rules)
        self.assertIn('(Proj field receiver) (Proj other target)',checker)
        self.assertIn('compare-native-from fuel budget checkFuel',checker)
        self.assertIn('KDNamedProjection field',checker)

    def test_eta_retains_original_inventory_nonempty_and_both_typings(self):
        rules=(K/'Rules/KernelCaseTyping.mon').read_text()
        body=rules.split('    KCRecordEta :',1)[1].split('    |',1)[0]
        for premise in ('RecordMember kernel','NonEmptyRecordFields fields',
                        'RecordEtaExpansion (open-record-fields n fields) receiver values',
                        'KernelHasType kernel Γ receiver (Global id)',
                        'KernelHasType kernel Γ (Record id values) (Global id)'):
            self.assertIn(premise,body)
        checker=(K/'Checkers/KernelRecordConversionChecking.mon').read_text()
        self.assertIn('Left RecordConversionEmptyEta',checker)
        self.assertIn('check-native-term checkFuel kernel Γ (Record id values) (Global id)',checker)

    def test_projection_beta_rechecks_the_exact_selected_value(self):
        text=(K/'Checkers/KernelRecordConversionChecking.mon').read_text()
        self.assertIn('find-record-value field values',text)
        self.assertIn('check-native-term checkFuel kernel Γ value A',text)
        self.assertIn('same-scoped value expected',text)
        self.assertIn('same-scoped A expectedType',text)

    def test_program_dispatch_and_compiler_evidence_cover_record_eta_beta(self):
        rules=(K/'Rules/KernelProgramGoals.mon').read_text()
        checker=(K/'Checkers/KernelProgramChecking.mon').read_text()
        evidence=(K/'Rules/KernelProgramEvidence.mon').read_text()
        for name in ('GoalRecordEta','GoalRecordProjectionBeta'):
            self.assertIn(name,rules);self.assertIn(name,checker)
            self.assertIn('goal-judgment ('+name,evidence)
        self.assertIn('HasTypedConversion',evidence)

    def test_sigma_fields_use_native_dependent_typing_after_projection_substitution(self):
        text=(K/'Checkers/KernelBidirectional.mon').read_text()
        for clause in ('native-sort (S fuel) kernel Γ valid (Sigma A B)',
                       'synth-native (S fuel) kernel Γ valid (Pair x y (Sigma A B))',
                       'synth-native (S fuel) kernel Γ valid (First pair)',
                       'synth-native (S fuel) kernel Γ valid (Second pair)'):
            self.assertIn(clause,text)
        for proof in ('KSigmaFormation domain codomain','KDependentPair first second formed',
                      'KFirstProjection typed','KSecondProjection typed'):
            self.assertIn(proof,text)

    def test_capability_dashboard_matches_the_native_record_rules(self):
        signature=(K/'Syntax/KernelSignature.mon').read_text()
        branch=signature.split('kernel-capabilities (KernelRecord',1)[1].split(';;; V.',1)[0]
        self.assertIn('ClosedRecordIntroductionAndProjection',branch)
        self.assertNotIn('RecordFormationOnly ∷',branch)
        admission=(K/'Checkers/KernelAdmission.mon').read_text()
        self.assertIn('request-phase (DeclareClosedRecord _) = EliminationAdmitted',admission)

    def test_actual_canaries_and_dependency_closure(self):
        text=(K/'Checkers/KernelRecordCanaries.mon').read_text()
        self.assertEqual(len(re.findall(r'^  assert-eq ',text,re.M)),20)
        graph=closure(CORE,'Syntax.Agda.Core.Checkers.KernelRecordCanaries')
        self.assertGreater(graph['count'],100)

    def test_source_snapshot_replay_rejects_hash_mutation(self):
        entry='Syntax.Agda.Core.Checkers.KernelRecordCanaries'
        graph=closure(CORE,entry)
        output=CORE.parent/'build/test/cycle118'
        output.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='manifest-',dir=output) as directory:
            manifest=Path(directory)/'record-closure.json'
            manifest.write_bytes(bytes_for(graph))
            command=[sys.executable,'-B',str(CORE/'tools/cycle101_bootstrap_closure.py'),
                     '--core',str(CORE),'--entry',entry,'--manifest',str(manifest),'--check']
            result=subprocess.run(command,capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            corrupted=json.loads(manifest.read_text())
            corrupted['modules'][0]['sha256']='0'*64
            manifest.write_bytes(bytes_for(corrupted))
            result=subprocess.run(command,capture_output=True,text=True)
            self.assertNotEqual(result.returncode,0)
            self.assertIn('source digests changed',result.stderr)

    def test_no_duplicate_kernel_or_proof_escape(self):
        for name in ('Rules/KernelRecordConversion.mon','Checkers/KernelRecordConversionChecking.mon'):
            text=(K/name).read_text()
            self.assertNotRegex(text,r'\bdata (?:SCExpr|KernelSignature|KernelHasType|KernelConverts)\b')
            for bad in ('unsafeCoerce','admitProof','fromBoolProof','postulate '):
                self.assertNotIn(bad,text)

if __name__=='__main__':unittest.main()
