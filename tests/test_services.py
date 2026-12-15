import json
import subprocess
import unittest
from unittest.mock import patch

from xos.config import ROOT


class ServiceTests(unittest.TestCase):
    def test_personal_projects_current_login_and_laptop_hooks(self):
        from xos.services import project
        plan=project({'profile':'personal','desktop':True,
                      'services':['personal','network','audio','printing','bluetooth']})
        self.assertIn('display-manager.service', plan['system'])
        self.assertNotIn('greetd.service', plan['system'])
        self.assertIn('emacs.service', plan['user'])
        self.assertIn('cups.socket', plan['system'])
        self.assertIn('avahi-daemon.service', plan['system'])
        self.assertIn('bluetooth.service', plan['system'])
    def test_projection_is_profile_specific_and_unknown_flags_fail(self):
        from xos.services import project
        quiet = project({'profile': 'quiet', 'desktop': True, 'services': ['network']})
        self.assertIn('greetd.service', quiet['system'])
        self.assertEqual(quiet['user'], [])
        with self.assertRaises(ValueError):
            project({'profile': 'x', 'desktop': True, 'services': ['unknown']})

    def test_public_json_route(self):
        result = subprocess.run(['make', '--no-print-directory', 'run',
                                 'ARGS=--service-plan --json'], cwd=ROOT, capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertEqual(json.loads(result.stdout)['scope'], 'declared target policy')

    def test_journal_requires_exact_projected_scope_and_unit(self):
        from xos.services import journal
        with patch('xos.services.subprocess.run') as run:
            with self.assertRaises(ValueError):
                journal({'system': ['dbus.service'], 'user': []}, 'system:dbus.service;reboot')
            run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
