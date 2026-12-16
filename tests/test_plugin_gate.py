"""Plugin realization has a public gate independent of ISO realization."""
import unittest


class PluginGateTests(unittest.TestCase):
    def test_public_plugin_gate_is_independent_of_iso_realization(self):
        from xos.cli import parse_arguments
        self.assertTrue(parse_arguments(['test','--plugins']).plugins)

    def test_selected_policy_gate_evaluates_both_live_and_installed_policy(self):
        from xos.cli import parse_arguments, tests
        from unittest.mock import patch
        from xos.config import ROOT
        args=parse_arguments(['test','--personal-policy'])
        with patch('xos.cli.nix_command',return_value=['nix']), patch('xos.cli.run_logged',return_value=0) as run:
            self.assertEqual(tests(args),0)
        command=run.call_args.args[0]
        for name in ('iso-resource-policy','personal-service-policy'):
            self.assertIn(f'path:{ROOT}#checks.x86_64-linux.{name}',command)
        self.assertIn('--no-update-lock-file',command)
        self.assertIn('--no-link',command)
