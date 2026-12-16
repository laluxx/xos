"""The Personal editor pin follows the measured running source, with an ISO-free gate."""
import json
import unittest
from unittest.mock import patch
from xos.config import ROOT


class PersonalEmacsTests(unittest.TestCase):
    def test_reference_source_and_archive_integrity_are_pinned(self):
        pin=json.loads((ROOT/'personal-builds.json').read_text())['emacs']
        self.assertEqual(pin['revision'],'ab80254e012e65128afb43f808fbcedebf19f68d')
        self.assertEqual(pin['version'],'32.0.50')
        self.assertEqual(pin['sha256'],'b73cee4c1e248ec1db6eb772c0a21488ddf2aaa6c0a77d144f2de0fcaef99e56')
        self.assertTrue(pin['url'].endswith('/'+pin['revision']))

    def test_public_editor_gate_realizes_the_editor_without_an_iso(self):
        from xos.cli import parse_arguments, tests
        args=parse_arguments(['test','--personal-emacs'])
        with patch('xos.cli.nix_command',return_value=['nix']), \
             patch('xos.cli.run_logged',return_value=0) as run:
            self.assertEqual(tests(args),0)
        command=run.call_args.args[0]
        self.assertIn(f'path:{ROOT}#personal-emacs',command)
        self.assertIn('--no-update-lock-file',command)
        self.assertIn('--no-link',command)
        self.assertFalse(any('#iso' in word for word in command))
