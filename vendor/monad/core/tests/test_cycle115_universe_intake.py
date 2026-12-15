"""Source-review contracts: never a claim of native execution or kernel typing."""
from pathlib import Path
import json
import re
import sys
import unittest

CORE=Path(__file__).resolve().parents[1]
U=CORE/'Logic/Derivation/Universe'
sys.path.insert(0,str(CORE/'tools'))
from cycle101_bootstrap_closure import closure

class IntakeContracts(unittest.TestCase):
    def test_archive_provenance_keeps_all_six_original_members(self):
        record=json.loads((CORE/'docs/Universe-Constraint-Engine-Intake.json').read_text())
        self.assertEqual(record['sha256'],'af3815cee29b24641e572ed645285ac1a55f9802f7374829cd7e154aedc97909')
        self.assertTrue(record['all_members_matched_applied_tree_before_review'])
        self.assertEqual(len(record['members']),6)
        self.assertEqual({Path(m['path']).stem for m in record['members']},
                         {'Polynomial','Constraints','Solver','Elaboration','Transactions','Canaries'})

    def test_actual_source_closure_is_complete(self):
        graph=closure(CORE,'Logic.Derivation.Universe.Canaries')
        self.assertGreaterEqual(graph['count'],8)

    def test_proposal_rechecks_current_ledger_and_defaulting_policy(self):
        text=(U/'Transactions.mon').read_text()
        start=text.index('accept-proposal fuel ledger')
        body=text[start:text.index(';;; IV.',start)]
        for premise in ('prepare-ledger (ledger-policy ledger)',
                        '(ledger-constraints ledger) (ledger-source ledger)',
                        'same-constraints? expected (elaboration-constraints solved)',
                        'UnknownSourceMetas missing','ConstraintLedgerChanged',
                        'recheck-elaboration fuel (ledger-source ledger) solved'):
            self.assertIn(premise,body)
        self.assertLess(body.index('same-constraints?'),body.index('recheck-elaboration'))

    def test_defaulting_remains_explicit_and_ledger_keeps_reverse_equality(self):
        text=(U/'Elaboration.mon').read_text()
        self.assertIn('case-default RequireExplicitConstraints input missing = Right (input, missing)',text)
        self.assertIn('input ++ map default-one missing',text)
        constraints=(U/'Constraints.mon').read_text()
        self.assertIn('compile-directed origin RightToLeft right left',constraints)
        self.assertIn('leftChecks ++ rightChecks',constraints)

    def test_solver_does_not_confuse_failed_candidate_with_unsatisfiability(self):
        text=(U/'Solver.mon').read_text()
        self.assertIn('UniversesBlocked (GraphBlocked err)',text)
        self.assertIn('UniversesBlocked (ObligationBlocked err)',text)
        self.assertIn('replay-original fuel (to-level-assignments env)',text)
        self.assertIn('recheck-candidate',text)

    def test_added_canaries_cover_equal_revision_branches_policy_and_forgery(self):
        text=(U/'Canaries.mon').read_text()
        for name in ('same-revision-ledger-rejected?', 'strict-policy-proposal-rejected?',
                     'forged-empty-ledger-rejected?', 'current-proposal-accepted?',
                     'origin-change-rejected?', 'forged-closed-source-rejected?'):
            self.assertGreaterEqual(text.count(name),3,name)
        self.assertGreaterEqual(len(re.findall(r'^  assert-eq ',text,re.M)),7)

if __name__=='__main__':unittest.main()
