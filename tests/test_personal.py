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
                '.config/emacs/elpa/demo-1.0/epdfinfo': '\x7fELFcompiled host helper',
                '.config/emacs/elpa/demo-1.0/build/CMakeCache.txt': 'generated build cache',
                '.config/emacs/elpa/demo-1.0/data/stdlib-changes': 'package metadata',
                '.config/emacs/elpa/demo-1.0/helper.py': 'print(1)',
                '.config/emacs/elpa/demo-1.0/spinner.gif': 'GIF89a',
                '.config/emacs/elpa/gnupg/pubring.kbx': 'keyring',
                '.config/emacs/lisp/game/puzzles/01.non': 'width 5',
                '.config/emacs/lisp/server/live-server': '#!/usr/bin/env node',
                '.config/emacs/lisp/server/old.tar.gz': 'archive',
                '.config/emacs/lisp/server/token.txt': 'never copy',
                '.config/emacs/history': 'private history',
                '.bashrc': 'alias ll="ls -l"\n',
                '.config/pokeget/banlist': 'Chewtle\nKubfu\n',
                '.config/pokeget/last-name': 'private session activity',
                '.local/bin/pokeget-ban-last': '#!/bin/bash\nprintf banned\n',
                '.config/user-dirs.dirs': 'XDG_PICTURES_DIR="$HOME/Pictures"\n',
                '.config/user-dirs.locale': 'en_US',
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
            self.assertIn('personal/home/.config/emacs/elpa/demo-1.0/data/stdlib-changes', captured)
            emacs='personal/home/.config/emacs/'
            for name in ('elpa/demo-1.0/helper.py','elpa/demo-1.0/spinner.gif',
                         'lisp/game/puzzles/01.non','lisp/server/live-server'):
                self.assertIn(emacs+name,captured)
            for name in ('elpa/gnupg/pubring.kbx','lisp/server/old.tar.gz','lisp/server/token.txt','history'):
                self.assertNotIn(emacs+name,captured)
            self.assertIn('personal/home/.bashrc',captured)
            self.assertIn('personal/home/.config/user-dirs.dirs',captured)
            self.assertIn('personal/home/.config/user-dirs.locale',captured)
            self.assertIn('personal/home/.config/pokeget/banlist',captured)
            self.assertIn('personal/home/.local/bin/pokeget-ban-last',captured)
            self.assertNotIn('personal/home/.config/pokeget/last-name',captured)
            self.assertFalse(any(path.endswith('.elc') for path in captured))
            self.assertFalse(any(path.endswith('epdfinfo') or 'CMakeCache' in path for path in captured))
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
            from unittest.mock import patch
            with patch.dict('os.environ',{'XOS_HYPR_PLUGINS':'/nix/store/fixture-cursor.so'}):
                prepare(ROOT/'personal', home, playground=True)
            import os, subprocess
            helper=home/'.local/bin/pokeget-ban-last'
            self.assertTrue(helper.read_text().startswith('#!/usr/bin/env bash'))
            (home/'.config/pokeget/last-name').write_text('XosFixture')
            for _ in range(2):
                subprocess.run([str(helper)],env=dict(os.environ,HOME=str(home)),capture_output=True,check=True)
            self.assertEqual((home/'.config/pokeget/banlist').read_text().splitlines().count('XosFixture'),1)
            settings=json.loads((home/'.local/state/quickshell/settings.json').read_text())
            self.assertEqual(settings['barStyle'], 'grouped')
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
            self.assertTrue('(or (daemonp) (server-running-p))' in (home/'.config/emacs/init.el').read_text(),
                            'A foreground daemon must not start a second server halfway through initialization')
            island=(home/'.config/quickshell/bar/widgets/DynamicIsland.qml').read_text()
            self.assertTrue('install: installPanel' in island, 'Installer panel is not integrated into the captured island')
            self.assertTrue('XosInstallService' in island, 'Missing live installer state subscription')
            self.assertTrue((home/'.config/quickshell/bar/island/InstallPanel.qml').is_file())
            compositor=(home/'.config/hypr/hyprland.lua').read_text()
            self.assertTrue('hl.plugin.load("/nix/store/fixture-cursor.so")' in compositor,
                            'Pinned compositor plugin must load before its settings modules')

    def test_refresh_replaces_a_clean_snapshot_and_refuses_local_edits(self):
        from xos import personal
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            def capture(target,**_):
                (target/'personal').mkdir(); (target/'personal/value').write_text('new')
                (target/'personal.json').write_text(json.dumps({'files':[{'path':'personal/value'}]}))
            (root/'personal/upstream').mkdir(parents=True); (root/'personal/value').write_text('old')
            (root/'personal/upstream/LICENSE').write_text('old')
            import hashlib
            digest=hashlib.sha256(b'old').hexdigest()
            (root/'personal.json').write_text(json.dumps({'files':[{'path':path,'sha256':digest}
                                              for path in ('personal/value','personal/upstream/LICENSE')]}))
            from unittest.mock import patch
            with patch.object(personal,'capture',capture):
                personal.refresh(root)
                self.assertEqual((root/'personal/value').read_text(),'new')
                self.assertEqual((root/'personal/upstream/LICENSE').read_text(),'old')
                self.assertEqual(len(json.loads((root/'personal.json').read_text())['files']),2)
                (root/'personal.json').write_text(json.dumps({'files':[{'path':'personal/value','sha256':digest}]}))
                with self.assertRaises(ValueError): personal.refresh(root)
                self.assertEqual((root/'personal/value').read_text(),'new')

    def test_captured_desktop_is_the_current_grouped_setup(self):
        settings=json.loads((ROOT/'personal/home/.local/state/quickshell/settings.json').read_text())
        self.assertEqual((settings['barStyle'],settings['barHeight'],settings['dockEdge'],settings['workspaceStyle']),
                         ('grouped',32,'bottom','dots'))
        self.assertTrue({'network','bluetooth','volume','battery'} <= {m for m in settings['barRight'] if isinstance(m,str)})

    def test_default_profile_has_current_desktop_not_the_starter(self):
        catalogue=json.loads((ROOT/'profiles.json').read_text())
        self.assertEqual(catalogue['default'], 'pixel')
        profile=next(p['manifest'] for p in catalogue['profiles'] if p['id']=='pixel')
        self.assertIn('personal', profile['services'])
        executables={p['nix'] for p in profile['packages']}
        self.assertTrue({'bashInteractive','networkmanager','coreutils','gnugrep','gnused'} <= executables,
                        'The captured island must resolve shell and network helpers from its service PATH')
        self.assertIn('kdePackages.sddm', {p['nix'] for p in profile['packages']})


if __name__ == '__main__':
    unittest.main()
