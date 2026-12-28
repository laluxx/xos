"""Browser integration must not use the owner's desktop session or home."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch


class BrowserIsolationTests(unittest.TestCase):
    def test_child_writes_stay_in_private_home_and_xdg_directories(self):
        from xos.webtest import browser_environment
        keys = ('HOME', 'XDG_CONFIG_HOME', 'XDG_CACHE_HOME', 'XDG_DATA_HOME',
                'XDG_STATE_HOME', 'XDG_RUNTIME_DIR')
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            host = root / 'host'
            host.mkdir()
            private = root / 'private'
            with patch.dict(os.environ, {key: str(host) for key in keys}):
                environment = browser_environment(private)
            script = '''
import json, os
from pathlib import Path
keys = json.loads(os.environ['FIXTURE_KEYS'])
for key in keys:
    (Path(os.environ[key]) / 'browser-write').write_text('private')
print(json.dumps({key: os.environ[key] for key in keys}))
'''
            result = subprocess.run([sys.executable, '-B', '-c', script],
                env=environment | {'FIXTURE_KEYS': json.dumps(keys)},
                capture_output=True, text=True, timeout=10)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(list(host.iterdir()), [])
            for value in json.loads(result.stdout).values():
                self.assertTrue(Path(value).resolve().is_relative_to(private.resolve()))
            self.assertEqual(Path(environment['XDG_RUNTIME_DIR']).stat().st_mode & 0o777, 0o700)

    def test_child_cannot_reach_inherited_desktop_or_credential_sockets(self):
        from xos.webtest import browser_environment
        sockets = {'DBUS_SESSION_BUS_ADDRESS': 'unix:path=/fixture/host-session',
                   'DBUS_SYSTEM_BUS_ADDRESS': 'unix:path=/fixture/host-system',
                   'DBUS_STARTER_ADDRESS': 'unix:path=/fixture/host-starter',
                   'GNOME_KEYRING_CONTROL': '/fixture/keyring',
                   'SSH_AUTH_SOCK': '/fixture/agent', 'DISPLAY': ':99',
                   'WAYLAND_DISPLAY': 'fixture-wayland', 'XAUTHORITY': '/fixture/auth'}
        with tempfile.TemporaryDirectory() as temporary, patch.dict(os.environ, sockets):
            root = Path(temporary)
            environment = browser_environment(root)
            for key, value in sockets.items():
                self.assertNotEqual(environment.get(key), value, key)
            for key in ('DBUS_SESSION_BUS_ADDRESS', 'DBUS_SYSTEM_BUS_ADDRESS'):
                address = environment[key]
                self.assertTrue(address.startswith('unix:path='))
                path = Path(address.removeprefix('unix:path='))
                self.assertTrue(path.is_relative_to(root))
                self.assertFalse(path.exists())


if __name__ == '__main__':
    unittest.main()
