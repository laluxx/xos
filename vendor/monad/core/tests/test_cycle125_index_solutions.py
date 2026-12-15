"""Trust-boundary regressions for source-owned dependent index solution replay."""
from pathlib import Path
import unittest
CORE=Path(__file__).resolve().parents[1];K=CORE/'Syntax/Agda/Core'
class IndexSolutionContracts(unittest.TestCase):
    def test_scoped_plan_and_original_map_grammar(self):
        s=(K/'Syntax/IndexRefinements.mon').read_text()
        for token in ('data IndexRefinementPlan','RefineEmpty','RetainIndex','InstantiateIndex',
                      'Term m','CMConsSubstitution','weaken n image'):
            self.assertIn(token,s)
        self.assertNotIn('data SCExpr',s)
    def test_source_and_target_equations_and_full_typed_maps_are_retained(self):
        s=(K/'Rules/KernelIndexSolutions.mon').read_text()
        for token in ('KernelIndexEquation','KernelIndexTelescope','KernelIndexInstantiation',
                      'KernelTypedMap','Extend Γ (Equal A lhs rhs)',
                      'Refl (reindex σ A) (reindex σ lhs)','CheckedIndexSolution'):
            self.assertIn(token,s)
        self.assertNotIn('CertifiedContextEquivalence',s)
    def test_checker_validates_original_before_replaying_all_proof_binders(self):
        s=(K/'Checkers/KernelIndexedUnification.mon').read_text()
        for token in ('check-index-refinement','check-typed-map','check-kernel-index-telescope',
                      'instantiate-index-telescope','IndexBlockedEquation','IndexProofMapRejected',
                      'CMConsSubstitution','reindex σ rhs'):
            self.assertIn(token,s)
    def test_original_goal_dispatch_and_handoff_are_integrated(self):
        for file in ('Rules/KernelProgramGoals.mon','Checkers/KernelProgramChecking.mon',
                     'Rules/KernelProgramEvidence.mon'):
            self.assertIn('GoalIndexSolution',(K/file).read_text())
        self.assertIn('HasIndexSolution',(K/'Rules/KernelProgramEvidence.mon').read_text())
    def test_actual_native_source_examples_exist(self):
        s=(K/'Checkers/KernelIndexedUnificationCanaries.mon').read_text()
        self.assertIn('\n\ntests\n',s)
        self.assertGreaterEqual(s.count('  assert-eq '),18)
        self.assertIn('| WorkRejected _ → True',s)

class SourceDelimiters(unittest.TestCase):
    def test_new_monad_code_has_balanced_delimiters(self):
        # Lexical smoke check because the native gate fails in a dependency
        # before these modules parse. This is NOT a Monad parser/typechecker.
        for file in ('Syntax/IndexRefinements.mon','Rules/KernelIndexSolutions.mon',
                     'Checkers/KernelIndexedUnification.mon','Checkers/KernelIndexedUnificationCanaries.mon'):
            source=(K/file).read_text().split(';;; Code:',1)[1]
            stack=[];quoted=False;escaped=False
            for line_no,line in enumerate(source.splitlines(),1):
                if line.lstrip().startswith((';','|')):continue
                for ch in line:
                    if ch=='"' and not escaped:quoted=not quoted
                    if not quoted:
                        if ch in '([':stack.append((ch,line_no))
                        elif ch in ')]':
                            self.assertTrue(stack,(file,line_no,ch))
                            first,where=stack.pop()
                            self.assertIn((first,ch),(('(',')'),('[',']')),(file,line_no,where))
                    escaped=(ch=='\\' and not escaped)
            self.assertFalse(stack,(file,stack))


class CompilerTrustBoundary(unittest.TestCase):
    def test_original_equations_are_checked_before_target_witness_search(self):
        s=(K/'Checkers/KernelIndexedUnification.mon').read_text()
        body=s.split('check-index-solution fuel budget kernel Γ plan requests =',1)[1]
        self.assertLess(body.index('check-kernel-index-telescope'),body.index('instantiate-index-telescope'))
        self.assertNotIn('data KernelHasType',s)
        self.assertNotIn('data KernelConverts',s)
    def test_safe_instance_model_and_no_k_boundary_are_registered(self):
        registry=(CORE.parent/'src/testing/contracts/test_agda_proof_submissions.py').read_text()
        self.assertEqual(registry.count('"Cycle125/DependentInstances.agda"'),2)
        proof=(CORE/'proofs/Cycle125/DependentInstances.agda').read_text()
        self.assertIn('--safe --without-K',proof)
        self.assertIn('retained-old-images',proof)
        self.assertIn('selected-loop',proof)

if __name__=='__main__':unittest.main()
