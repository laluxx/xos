import io
import json
from pathlib import Path
import sys
import tarfile
import tempfile
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import install_release as install


class RecoveryTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.parent = Path(self.tmp.name)
        self.root = self.parent / 'quickshell'
        self.root.mkdir()
        self.name = 'components/SpatialNavigation.js'
        self.path = self.root / self.name
        self.path.parent.mkdir()
        self.old = b'old policy'
        self.new = b'current policy'
        self.records = {self.name: {'path': self.name,
                                   'after': [install.hash_bytes(self.new), 0o644],
                                   'known': [[install.hash_bytes(self.old), 0o644]]}}

    def test_missing_prior_cycle_repaired_and_idempotent(self):
        changes, conflicts = install.plan(self.root, self.records)
        self.assertEqual(changes, [(self.name, None)])
        self.assertFalse(conflicts)
        install.apply(self.root, self.records, {self.name: self.new}, changes)
        self.assertEqual(self.path.read_bytes(), self.new)
        self.assertEqual(install.plan(self.root, self.records), ([], []))

    def test_known_previous_release_is_backed_up(self):
        self.path.write_bytes(self.old)
        changes, conflicts = install.plan(self.root, self.records)
        self.assertFalse(conflicts)
        backup = install.apply(self.root, self.records, {self.name: self.new}, changes)
        self.assertEqual((backup / self.name).read_bytes(), self.old)
        self.assertEqual(self.path.read_bytes(), self.new)

    def test_unknown_edit_is_a_conflict(self):
        self.path.write_bytes(b'local edit')
        changes, conflicts = install.plan(self.root, self.records)
        self.assertFalse(changes)
        self.assertEqual(len(conflicts), 1)
        self.assertEqual(self.path.read_bytes(), b'local edit')

    def test_symlink_and_reference_rejected(self):
        self.path.symlink_to(self.parent / 'outside')
        self.assertTrue(install.plan(self.root, self.records)[1])
        for name in ('caelestia/shell.qml','../out','/absolute','./x','.git/config'):
            with self.assertRaises(ValueError):
                install.safe(name)

    def archive(self, data, extra=None):
        file = self.parent / 'bundle.tar.gz'
        index = json.dumps({'schema': 1, 'cycle': '10', 'files': list(self.records.values())}).encode()
        with tarfile.open(file, 'w:gz') as tar:
            for name, payload in [(install.INDEX,index), ('quickshell/'+self.name,data)] + (extra or []):
                info = tarfile.TarInfo(name)
                info.mode = 0o644
                info.size = len(payload)
                tar.addfile(info, io.BytesIO(payload))
        return file

    def test_bundle_integrity_and_unindexed_payload(self):
        records, data = install.read_bundle(self.archive(self.new))
        self.assertEqual(records,self.records)
        self.assertEqual(data[self.name], self.new)
        with self.assertRaises(ValueError):
            install.read_bundle(self.archive(b'corrupt'))
        with self.assertRaises(ValueError):
            install.read_bundle(self.archive(self.new,[('quickshell/extra.qml', b'bad')]))
        with self.assertRaises(ValueError):
            install.read_bundle(self.archive(self.new,[('quickshell/'+self.name, self.new)]))

    def test_concurrent_edit_not_overwritten(self):
        changes, _ = install.plan(self.root,self.records)
        self.path.write_bytes(b'new local edit')
        with self.assertRaises(ValueError):
            install.apply(self.root,self.records,{self.name:self.new},changes)
        self.assertEqual(self.path.read_bytes(),b'new local edit')
