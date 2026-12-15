import importlib.util
import json
from pathlib import Path
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


def load(name):
    spec = importlib.util.spec_from_file_location(name, ROOT / 'scripts' / (name + '.py'))
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


delta = load('cycle_delta')
environment = load('environment_snapshot')


class ReleaseTests(unittest.TestCase):
    def test_reproducible_release_and_conflicts(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            path = root / 'component.qml'
            manifest = {'cycle': '04', 'files': [{'path': path.name, 'before': None, 'after': None}]}
            self.assertEqual(delta.verify(root, manifest, 'before'), [])
            path.write_text('Item {}\n')
            manifest['files'][0]['after'] = delta.digest(path)
            self.assertEqual(delta.verify(root, manifest, 'after'), [])
            self.assertTrue(delta.verify(root, manifest, 'before'))
            manifest_path = root / delta.release_manifest_name(manifest)
            manifest_path.parent.mkdir()
            manifest_path.write_text(json.dumps(manifest))
            a, b = root / 'a.tar.gz', root / 'b.tar.gz'
            delta.pack(root, manifest, a)
            delta.pack(root, manifest, b)
            self.assertEqual(a.read_bytes(), b.read_bytes())
            path.write_text('Item { width: 1 }\n')
            self.assertTrue(delta.verify(root, manifest, 'after'))
            with self.assertRaises(ValueError):
                delta.pack(root, manifest, b)

    def test_protected_paths(self):
        for name in ('../outside', '/absolute', 'caelestia/config.qml', './relative'):
            with self.subTest(name=name), self.assertRaises(ValueError):
                delta.safe_path(name)

    def test_rejects_duplicate_and_symlink_paths(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            entry = {'path': 'thing', 'before': None, 'after': None}
            with self.assertRaises(ValueError):
                delta.verify(root, {'cycle': '04', 'files': [entry, entry]}, 'before')
            (root / 'other').mkdir()
            (root / 'link').symlink_to(root / 'other', target_is_directory=True)
            with self.assertRaises(ValueError):
                delta.verify(root, {'cycle': '04', 'files': [{'path': 'link/file', 'before': None, 'after': None}]}, 'before')

    def test_executable_mode_is_verified(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            file = root / 'script'
            file.write_text('test')
            file.chmod(0o644)
            entry = {'path': 'script', 'after': delta.digest(file), 'after_mode': 0o755}
            manifest = {'cycle': '04', 'files': [entry]}
            self.assertTrue(delta.verify(root, manifest, 'after'))
            file.chmod(0o755)
            self.assertEqual(delta.verify(root, manifest, 'after'), [])

    def test_snapshot_hash_is_content_based(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / 'settings.json'
            self.assertIsNone(environment.sha256(path))
            path.write_text('{}')
            self.assertEqual(environment.sha256(path), delta.digest(path))
            path.write_text('{"motionScale": 50}')
            self.assertNotEqual(environment.sha256(path), environment.sha256(ROOT / 'theme/MotionTokens.js'))
