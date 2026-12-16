"""The actual Personal terminal fork and offline behavioral check have a public gate."""
import unittest
from unittest.mock import patch
from xos.config import ROOT

class PokegetTests(unittest.TestCase):
    def test_public_gate_builds_the_offline_fork_behavior_check(self):
        from xos.cli import parse_arguments, tests
        args=parse_arguments(['test','--personal-pokeget'])
        with patch('xos.cli.nix_command',return_value=['nix']), \
             patch('xos.cli.run_logged',return_value=0) as run:
            self.assertEqual(tests(args),0)
        command=run.call_args.args[0]
        self.assertIn(f'path:{ROOT}#personal-pokeget',command)
        self.assertIn('--no-update-lock-file',command)
        self.assertIn('--no-link',command)
        self.assertFalse(any('#iso' in word for word in command))
