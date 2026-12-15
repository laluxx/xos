"""Current-desktop capture: source and preferences, never user activity or secrets."""
import hashlib
import json
import tempfile
import unittest
from pathlib import Path

from xos.config import ROOT


class PersonalProfileTests(unittest.TestCase):
    def test_capture_preserves_current_preferences_and_excludes_activity(self):
        from xos.personal import capture
        with tempfile.TemporaryDirectory() as tmp:
            base = Path(tmp); home = base/'home'; root = base/'source'
            home.mkdir(); root.mkdir()
            for name, value in {
                '.config/quickshell/shell.qml': 'import Quickshell\nShellRoot {}\n',
                '.config/hypr/hyprland.lua': '-- current bindings\n',
                '.local/state/quickshell/settings.json': json.dumps({'barStyle': 'bezel', 'barHeight': 24}),
                '.local/state/quickshell/state.json': json.dumps({'activeTheme': 'catppuccin_mocha', 'currentWallpaper': str(home/'gradient.jpg'), 'currentMotion': ''}),
                '.local/state/quickshell/clipboard.json': 'private history',
                '.config/quickshell/.terminal-python/cache.py': 'cache',
                '.config/quickshell/credentials.json': 'never copy',
                '.config/quickshell/theme/MotionTokens.js': 'var duration = 200;',
                '.config/emacs/elpa/demo-1.0/demo.el': '(provide \'demo)',
                '.config/emacs/elpa/demo-1.0/demo-pkg.el': '(define-package "demo" "1.0" "demo" nil)',
                '.config/emacs/elpa/demo-1.0/demo.elc': 'compiled host bytecode',
            }.items():
                path = home/name; path.parent.mkdir(parents=True, exist_ok=True); path.write_text(value)
            (home/'gradient.jpg').write_bytes(b'wallpaper fixture')
            (root/'imports.json').write_text('existing imports preserved')
            result = capture(root, home, system=None)
            self.assertEqual((root/'imports.json').read_text(), 'existing imports preserved')
            self.assertEqual(result['preferences']['barStyle'], 'bezel')
            self.assertEqual(result['wallpaper']['sha256'], hashlib.sha256(b'wallpaper fixture').hexdigest())
            captured = [entry['path'] for entry in result['files']]
            self.assertFalse(any('clipboard' in path or 'credentials' in path or '.terminal-python' in path for path in captured))
            self.assertIn('personal/home/.config/emacs/elpa/demo-1.0/demo.el', captured)
            self.assertIn('personal/home/.config/quickshell/theme/MotionTokens.js', captured)
            self.assertFalse(any(path.endswith('.elc') for path in captured))
            with self.assertRaises(ValueError):
                capture(root, home, system=None)

    def test_seed_does_not_replace_user_edits(self):
        from xos.personal import seed
        with tempfile.TemporaryDirectory() as tmp:
            base=Path(tmp); source=base/'snapshot'; home=base/'home'
            (source/'home/.config/kitty').mkdir(parents=True)
            (source/'home/.config/kitty/kitty.conf').write_text('captured settings')
            seed(source, home)
            path=home/'.config/kitty/kitty.conf'
            self.assertEqual(path.read_text(), 'captured settings')
            path.write_text('my later edit')
            seed(source, home)
            self.assertEqual(path.read_text(), 'my later edit')

    def test_snapshot_matches_ledger(self):
        from xos.personal import verify
        self.assertEqual(verify(), [])

    def test_portable_adapters_keep_visual_settings_and_use_actual_shell(self):
        from xos.personal import prepare
        with tempfile.TemporaryDirectory() as tmp:
            home=Path(tmp)/'home'
            prepare(ROOT/'personal', home, playground=True)
            settings=json.loads((home/'.local/state/quickshell/settings.json').read_text())
            self.assertEqual(settings['barStyle'], 'bezel')
            self.assertEqual(settings, json.loads((ROOT/'personal/home/.local/state/quickshell/settings.json').read_text()))
            startup=(home/'.config/hypr/modules/autostart.lua').read_text()
            self.assertIn('quickshell', startup)
            self.assertNotIn('caelestia', startup)
            self.assertNotIn('gpu-screen-recorder', startup)
            self.assertNotIn('--systemd', startup)
            kitty=(home/'.config/kitty/kitty.conf').read_text()
            self.assertNotIn('/usr/bin/bash', kitty)
            self.assertIn('font_size 16', kitty)
            self.assertTrue((home/'.local/share/wallpapers/gradient.jpg').is_file())

    def test_default_profile_has_current_desktop_not_the_starter(self):
        catalogue=json.loads((ROOT/'profiles.json').read_text())
        self.assertEqual(catalogue['default'], 'personal')
        profile=next(p['manifest'] for p in catalogue['profiles'] if p['id']=='personal')
        self.assertIn('personal', profile['services'])
        self.assertIn('kdePackages.sddm', {p['nix'] for p in profile['packages']})


if __name__ == '__main__':
    unittest.main()
