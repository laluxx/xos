import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import bind_utilities
import island_changelog
import island_files
import island_terminal


class Files(unittest.TestCase):
    def test_directory_order_filter_and_special_files(self):
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)
            (p / 'z-folder').mkdir()
            (p / 'B.txt').touch(); (p / 'a.txt').touch(); (p / '.hidden').touch()
            (p / 'link').symlink_to(p / 'a.txt'); os.mkfifo(p / 'pipe')
            data = island_files.directory(folder)
            self.assertEqual([r['name'] for r in data['entries']], ['z-folder', 'a.txt', 'B.txt', 'link'])
            self.assertTrue(data['entries'][-1]['symlink'])
            self.assertEqual(island_files.directory(folder, query='TXT')['count'], 2)
            self.assertEqual(island_files.directory(folder, hidden=True)['count'], 5)
            self.assertEqual(island_files.directory(folder, limit=1)['count'], 4)
            self.assertEqual(len(island_files.directory(folder, limit=1)['entries']), 1)
            self.assertEqual(data['parent'], str(p.parent))

    def test_invalid_directory_returns_json(self):
        worker = Path(island_files.__file__)
        result = subprocess.run([sys.executable, str(worker), '/nonexistent-cycle32-test'], capture_output=True, text=True, check=True)
        self.assertFalse(json.loads(result.stdout)['ok'])

    def test_large_directory_is_bounded(self):
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)
            for n in range(1505):
                (p / f'{n:04d}').touch()
            data = island_files.directory(folder, limit=99999)
            self.assertEqual(data['count'], 1505)
            self.assertEqual(len(data['entries']), 1500)
            self.assertEqual(data['entries'][-1]['name'], '1499')


class Changelog(unittest.TestCase):
    def test_discovery_numeric_sort_and_untrusted_names(self):
        with tempfile.TemporaryDirectory() as folder:
            p = Path(folder)
            for n in ['02', '32', '100']:
                (p / f'CYCLE-{n}.md').write_text(f'# Cycle {n}\n\n## Changes\n- Item')
            (p / 'CYCLE-foo.md').write_text('wrong')
            (p / 'CYCLE-99.md').symlink_to(p / 'CYCLE-32.md')
            rows = island_changelog.versions(p)
            self.assertEqual([r['cycle'] for r in rows], [100, 32, 2])
            self.assertEqual(rows[1]['title'], 'Cycle 32')
            self.assertIn('## Changes', rows[1]['markdown'])
            (p / 'CYCLE-101.md').write_text('x' * (island_changelog.MAX_NOTE + 1))
            row = island_changelog.versions(p)[0]
            self.assertTrue(row['truncated'])
            self.assertEqual(len(row['markdown']), island_changelog.MAX_NOTE)

    def test_current_cycle_has_canonical_note(self):
        rows = island_changelog.versions()
        inventory = json.loads((island_changelog.ROOT / 'release-stack.json').read_text())
        latest = int(inventory['cycle'])
        self.assertEqual(rows[0]['cycle'], latest)
        self.assertIn('Island utilities', next(row['title'] for row in rows if row['cycle'] == 32))
        self.assertEqual([row['cycle'] for row in rows], list(range(latest, max(0,latest-200), -1)))


class Terminal(unittest.TestCase):
    def test_dimensions(self):
        self.assertEqual(island_terminal.dimensions(0, 0), (10, 4))
        self.assertEqual(island_terminal.dimensions(1000, 1000), (180, 60))
        self.assertEqual(island_terminal.dimensions(80, 24), (80, 24))

    def test_missing_dependency_is_structured(self):
        # -S reliably excludes third-party site-packages, even on a host with pyte.
        env = dict(os.environ)
        env.pop('PYTHONPATH', None)
        p = subprocess.run([sys.executable, '-S', island_terminal.__file__], env=env, text=True, capture_output=True, timeout=5)
        self.assertEqual(p.returncode, 2)
        self.assertEqual(json.loads(p.stdout)['kind'], 'error')


class Bindings(unittest.TestCase):
    def test_conflicts_never_classify_free(self):
        tool = '/usr/bin/qs'
        self.assertEqual(bind_utilities.classify([], 'L', tool), 'free')
        occupied = {'modmask':72,'key':'L','dispatcher':'exec','arg':'other'}
        self.assertEqual(bind_utilities.classify([occupied], 'L', tool), 'conflict')
        code = {'modmask':72,'keycode':30}
        self.assertEqual(bind_utilities.classify([code], 'L', tool), 'conflict')
        owned = {**occupied,'arg':bind_utilities.command('L',tool)}
        self.assertEqual(bind_utilities.classify([owned], 'L', tool), 'installed')
        opaque = {**owned, 'dispatcher':'HL.Dispatcher(exec_cmd)', 'arg':'187', 'description':bind_utilities.description('L')}
        self.assertEqual(bind_utilities.classify([opaque], 'L', tool), 'installed')
        self.assertEqual(bind_utilities.classify([{**opaque,'description':'unrelated'}], 'L', tool), 'conflict')
        self.assertEqual(bind_utilities.classify([owned,code], 'L', tool), 'conflict')
        self.assertEqual(bind_utilities.classify([{**owned,'submap':'resize'}], 'L', tool), 'conflict')
