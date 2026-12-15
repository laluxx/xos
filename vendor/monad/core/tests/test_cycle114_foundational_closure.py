"""Foundational source closure and provenance contracts, not Monad execution."""
from pathlib import Path
import re
import sys
import unittest

CORE=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(CORE/'tools'))
from cycle101_bootstrap_closure import closure
from cycle114_foundation import check_canaries, audit

class FoundationContracts(unittest.TestCase):
    def test_foundation_canary_closure_is_complete(self):
        graph=closure(CORE,'Syntax.Agda.Core.Checkers.ParameterUsageCanaries')
        self.assertGreater(graph['count'],10)

    def test_original_namespace_and_telescope_sources_are_restored(self):
        for name in ('Parameters','Module','Globals'):
            path=CORE/'Syntax/Agda/Core/Syntax'/f'{name}.mon'
            self.assertTrue(path.is_file(),str(path))
            text=path.read_text()
            self.assertIn(f'module Syntax.Agda.Core.Syntax.{name} where',text)
            self.assertNotIn('unsafeCoerce',text)
            self.assertNotIn('postulate ',text)

    def test_occurrence_visits_inductive_and_case_extensions(self):
        text=(CORE/'Syntax/Agda/Core/Syntax/Parameters.mon').read_text()
        for pattern in ('occurs i (Con','occurs i (Record','occurs i (Proj',
                        'occurs i (Case','occurs (FS i) P','occurs-in-fields'):
            self.assertIn(pattern,text)

    def test_recovered_module_members_keep_identity_under_substitution(self):
        text=(CORE/'Syntax/Agda/Core/Syntax/Module.mon').read_text()
        for premise in ('substitute-member','reindex σ A','reindex σ body',
                        'presentation-origin','Private → Nothing','Ambiguous'):
            self.assertIn(premise,text)

    def test_erased_body_acceptance_contains_structural_absence(self):
        rules=(CORE/'Syntax/Agda/Core/Rules/ParameterUsage.mon').read_text()
        checker=(CORE/'Syntax/Agda/Core/Checkers/ParameterUsage.mon').read_text()
        self.assertIn('Unused FZ body',rules)
        self.assertIn('RuntimeBodyChecked Zero body',rules)
        self.assertNotIn('RuntimeBodyChecked One body',rules)
        self.assertIn('certify-unused FZ body',checker)
        self.assertIn('Left (LinearUseNeedsCounting name)',checker)
        self.assertNotIn('same-variable',checker)
        self.assertNotIn('occurs ',checker)

    def test_all_original_term_constructors_have_absence_rules_and_search(self):
        rules=(CORE/'Syntax/Agda/Core/Rules/ParameterUsage.mon').read_text()
        checker=(CORE/'Syntax/Agda/Core/Checkers/ParameterUsage.mon').read_text()
        syntax=(CORE/'Syntax/Agda/Core/Syntax/Term.mon').read_text()
        constructors=re.findall(r'^pattern (\w+)',syntax,re.M)
        for name in constructors:
            self.assertRegex(rules,rf'Unused i \(?{name}\b')
            self.assertRegex(checker,rf'certify-unused (?:i|_) \(?{name}\b')
        self.assertIn('certify-unused (FS (FS i)) P',checker)
        self.assertIn('certify-unused (FS i) P',checker)

    def test_canaries_include_erasure_capture_and_module_boundaries(self):
        text=(CORE/'Syntax/Agda/Core/Checkers/ParameterUsageCanaries.mon').read_text()
        ids=re.findall(r'FoundationCase (114\d\d)',text)
        self.assertEqual(len(ids),16)
        self.assertEqual(len(set(ids)),16)
        for boundary in ('ElimJ','Case','Record','Con','Lam','Private',
                         'check-certified-runtime-binder','substitute-module',
                         'validate-view','register-many'):
            self.assertIn(boundary,text)

    def test_audit_separates_closed_foundation_from_full_core_debt(self):
        report=audit(CORE)
        self.assertEqual(report['native'],'UNVERIFIED')
        self.assertEqual(report['authored_cases'],16)
        missing=report['unresolved_full_core']
        self.assertEqual([item['module'] for item in missing],
                         sorted({item['module'] for item in missing}))
        self.assertTrue(all(item['imported_by'] for item in missing))

    def test_duplicate_canary_and_removed_assertion_are_rejected(self):
        text=(CORE/'Syntax/Agda/Core/Checkers/ParameterUsageCanaries.mon').read_text()
        with self.assertRaises(ValueError):
            check_canaries(text.replace('FoundationCase 11416','FoundationCase 11415'))
        with self.assertRaises(ValueError):
            check_canaries(text.replace('  assert-eq linear-rejected?', '  removed linear-rejected?'))

if __name__=='__main__':unittest.main()
