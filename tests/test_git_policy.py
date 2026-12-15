import subprocess
import shutil
import tempfile
import unittest
from pathlib import Path
from xos.config import ROOT


class CommitPolicyTests(unittest.TestCase):
    def test_subject_contract(self):
        with tempfile.TemporaryDirectory() as tmp:
            message = Path(tmp)/'message'
            for subject, valid in [('feat(installer): show measured progress', True),
                                   ('fix(ci): preserve failed gate evidence', True),
                                   ('stuff', False), ('feat: '+('a'*80), False)]:
                message.write_text(subject+'\n\nValidation: make check ARGS=--ci\n')
                result = subprocess.run(['bash', str(ROOT/'.githooks/commit-msg'), str(message)],
                                        capture_output=True, text=True)
                self.assertEqual(result.returncode == 0, valid, result.stderr)

    def test_hook_needs_only_bash_on_minimal_runners(self):
        with tempfile.TemporaryDirectory() as tmp:
            message = Path(tmp)/'message'
            message.write_text('fix(ci): run without optional host search tools\n\nValidation: portable regression passed\n')
            result = subprocess.run([shutil.which('bash'), str(ROOT/'.githooks/commit-msg'), str(message)],
                                    env={'PATH': tmp}, capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == '__main__':
    unittest.main()
