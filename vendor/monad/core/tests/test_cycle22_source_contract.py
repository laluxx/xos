"""Mutation tests of Cycle 22's structural and trust separation contract."""
from pathlib import Path
from tempfile import TemporaryDirectory
import shutil
import unittest
from check_cycle22_independence import inspect, FILES

ROOT=Path(__file__).resolve().parents[1]

class SourceContracts(unittest.TestCase):
    def test_original_passes(self):
        self.assertEqual(inspect(ROOT),[])
    def with_mutation(self, name, edit, expected):
        with TemporaryDirectory() as d:
            dest=Path(d)
            for file in FILES:
                path=dest/file
                path.parent.mkdir(parents=True,exist_ok=True)
                shutil.copyfile(ROOT/file,path)
            target=dest/name
            target.write_text(edit(target.read_text()))
            problems=inspect(dest)
            self.assertTrue(any(expected in problem for problem in problems),problems)
    def test_reject_missing_second_checker(self):
        with TemporaryDirectory() as d:
            root=Path(d)
            self.assertIn('missing tests/independent_kernel_reference.py',inspect(root))
    def test_reject_shared_first_checker_import(self):
        self.with_mutation('tests/independent_kernel_reference.py',
          lambda s:s+'\nimport scoped_kernel_reference\n', 'imports first')
    def test_reject_shared_artifact_parser(self):
        self.with_mutation('tests/independent_kernel_reference.py',
          lambda s:s+'\nfrom kernel_artifact_reference import decode\n', 'imports first')
    def test_reject_unchecked_monad_admit(self):
        self.with_mutation('Logic/Derivation/IndependentKernel.mon',
          lambda s:s+'\n  ICAdmit : ICClosedJudgment -> ICComparison\n', 'unchecked theorem-admission')
    def test_reject_removed_independent_inference(self):
        self.with_mutation('tests/independent_kernel_reference.py',
          lambda s:s.replace('def infer(', 'def infer_broken('), 'algorithm missing infer')
    def test_reject_removed_unknown_branch(self):
        self.with_mutation('tests/independent_kernel_reference.py',
          lambda s:s.replace("return Review('UNKNOWN'", "return Review('REJECTED'"), 'wire/trust')
    def test_reject_missing_two_checker_comparison(self):
        self.with_mutation('tests/dual_kernel_reference.py',
          lambda s:s.replace('second.review(blob', 'first.review(blob'), 'comparison missing')
    def test_reject_paper_without_universe_notation(self):
        self.with_mutation('docs/Derivation-Independent-Kernel.org',
          lambda s:s.replace('𝒰','Universe'), 'Unicode missing 𝒰')

if __name__=='__main__': unittest.main()
