"""Source and trust contracts for scoped universe closing and real admission."""
from pathlib import Path
import re
import json
import subprocess
import tempfile
import sys
import unittest
CORE=Path(__file__).resolve().parents[1];K=CORE/'Syntax/Agda/Core'
sys.path.insert(0,str(CORE/'tools'))
from cycle101_bootstrap_closure import closure, bytes_for

class ScopedUniverseContracts(unittest.TestCase):
    def test_closed_order_is_generic_and_records_share_it(self):
        levels=(K/'Syntax/LevelSemantics.mon').read_text()
        self.assertIn('data NaturalBelow',levels)
        self.assertIn('data ClosedLevelBelow',levels)
        self.assertIn('LevelValue a left',levels)
        self.assertIn('LevelValue b right',levels)
        self.assertIn('NaturalBelow left right',levels)
        records=(K/'Rules/RecordFormation.mon').read_text()
        self.assertIn('type RecordNatBelow a b = NaturalBelow a b',records)

    def test_all_scoped_constructors_have_indexed_closing(self):
        text=(K/'Syntax/ScopedUniverseClosing.mon').read_text()
        for name in ('V','Global','U','Pi','Lam','App','Sigma','Pair','First','Second',
                     'Unit','Trivial','Equal','Refl','ElimJ','Let','Ascribe','Con','Record','Proj','Case'):
            self.assertRegex(text,rf'(?:\(|\s){name}(?:\s|\))')
        for relation in ('UniverseTermClosing','UniverseTermsClosing','UniverseFieldsClosing',
                         'UniverseContextClosing','UniverseLevelClosing'):
            self.assertIn('data '+relation,text)
        self.assertEqual(len(re.findall(r'^  close-universe-term \(S fuel\)',text,re.M)),21)
        self.assertIn('Term (S (S n))',text)
        self.assertIn('(Case scrutinee motive fields)',text)

    def test_meta_expansion_uses_rigid_assignment_and_closed_parameter_arguments(self):
        text=(K/'Syntax/ScopedUniverseClosing.mon').read_text()
        self.assertIn('GroundBindingMember',text)
        self.assertIn('UniverseLevelClosing rigids [] (reify polynomial) closed',text)
        self.assertIn('ClosedLevel closed',text)
        self.assertIn('LevelValue closed value',text)

    def test_scope_validation_precedes_numeric_instantiation(self):
        text=(K/'Checkers/KernelScopedUniverseChecking.mon').read_text()
        start=text.index('replay-scoped-universe-proposal :')
        body=text[start:]
        self.assertLess(body.index('validate-universe-scopes'),body.index('close-universe-context'))
        self.assertIn('rigid-support polynomial',text)
        self.assertIn('ScopeEscapingMeta',text)
        self.assertIn('ScopeUnknownMeta',text)

    def test_solver_is_reused_and_full_current_ledger_is_replayed(self):
        text=(K/'Checkers/KernelScopedUniverseChecking.mon').read_text()
        self.assertIn('solve-universes solveFuel prepared',text)
        self.assertIn('recheck-candidate solveFuel prepared proposal',text)
        self.assertIn('case-default policy input missing',text)
        self.assertIn('replay-closed-constraints closeFuel rigids bindings prepared',text)
        self.assertNotIn('data Polynomial',text)
        self.assertNotIn('data DCLevel',text)

    def test_duplicate_assignments_are_checked_before_canonical_readback(self):
        text=(K/'Checkers/KernelScopedUniverseChecking.mon').read_text()
        body=text.split('replay-scoped-universe-proposal :',1)[1]
        self.assertIn('canonical-environment validated',body)
        self.assertLess(body.index('recheck-candidate solveFuel prepared proposal'),
                        body.index('canonical-environment validated'))
        self.assertLess(body.index('canonical-environment validated'),
                        body.index('validate-universe-scopes rigids metas bindings'))

    def test_certificate_retains_both_syntax_closing_and_actual_native_typing(self):
        text=(K/'Rules/KernelScopedUniverseAdmission.mon').read_text()
        for premise in ('UniverseContextClosing rigids bindings sourceΓ Γ',
                        'UniverseTermClosing rigids bindings source result',
                        'UniverseTermClosing rigids bindings sourceType A',
                        'ClosedUniverseConstraints rigids bindings prepared',
                        'KernelValidContext kernel Γ','KernelHasType kernel Γ result A'):
            self.assertIn(premise,text)
        checking=(K/'Checkers/KernelScopedUniverseChecking.mon').read_text()
        self.assertIn('check-native-context checkFuel kernel closedΓ',checking)
        self.assertIn('check-native-term checkFuel kernel closedΓ result A',checking)

    def test_original_goal_and_evidence_handoff(self):
        for path in ('Rules/KernelProgramGoals.mon','Checkers/KernelProgramChecking.mon',
                     'Rules/KernelProgramEvidence.mon'):
            self.assertIn('GoalScopedUniverseTyping',(K/path).read_text())
        checking=(K/'Checkers/KernelScopedUniverseChecking.mon').read_text()
        for check in ('same-universe-context closedΓ expectedΓ','same-scoped result expected',
                      'same-scoped A expectedType'):
            self.assertIn(check,checking)

    def test_canaries_and_closed_source_closure(self):
        text=(K/'Checkers/KernelScopedUniverseCanaries.mon').read_text()
        self.assertEqual(len(re.findall(r'^  assert-eq ',text,re.M)),20)
        self.assertGreater(closure(CORE,'Syntax.Agda.Core.Checkers.KernelScopedUniverseCanaries')['count'],100)

    def test_mechanized_level_model_is_registered(self):
        registry=(CORE.parent/'src/testing/contracts/test_agda_proof_submissions.py').read_text()
        self.assertEqual(registry.count('"Cycle119/ScopedLevelAction.agda"'),2)
        proof=(CORE/'proofs/Cycle119/ScopedLevelAction.agda').read_text()
        self.assertIn('--safe --without-K',proof)
        self.assertIn('close-sound :',proof)
        self.assertIn('act-sound :',proof)

    def test_generated_manifest_rejects_changed_source_hash(self):
        entry='Syntax.Agda.Core.Checkers.KernelScopedUniverseCanaries'
        graph=closure(CORE,entry)
        output=CORE.parent/'build/test/cycle119'
        output.mkdir(parents=True,exist_ok=True)
        with tempfile.TemporaryDirectory(prefix='manifest-',dir=output) as directory:
            manifest=Path(directory)/'closure.json';manifest.write_bytes(bytes_for(graph))
            command=[sys.executable,'-B',str(CORE/'tools/cycle101_bootstrap_closure.py'),
                     '--core',str(CORE),'--entry',entry,'--manifest',str(manifest),'--check']
            result=subprocess.run(command,capture_output=True,text=True)
            self.assertEqual(result.returncode,0,result.stderr)
            bad=json.loads(manifest.read_text());bad['modules'][0]['sha256']='0'*64
            manifest.write_bytes(bytes_for(bad))
            self.assertNotEqual(subprocess.run(command,capture_output=True,text=True).returncode,0)

    def test_no_kernel_authority_from_solver_status(self):
        for path in ('Syntax/ScopedUniverseClosing.mon','Rules/KernelScopedUniverseAdmission.mon',
                     'Checkers/KernelScopedUniverseChecking.mon'):
            text=(K/path).read_text()
            self.assertNotRegex(text,r'\bdata (?:SCExpr|KernelSignature|KernelHasType|KernelConverts|Polynomial|DCLevel)\b')
            for forbidden in ('postulate ','unsafeCoerce','admitProof','fromBoolProof'):
                self.assertNotIn(forbidden,text)

if __name__=='__main__':unittest.main()
