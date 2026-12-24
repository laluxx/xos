"""Exercise release generation and verification against disposable snapshots."""
import gzip
import importlib.util
import io
import json
from pathlib import Path
import shutil
import tarfile
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location('release_cycle', ROOT / 'scripts/release_cycle.py')
release = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(release)


class ReleaseCycleTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.workspace = Path(self.temp.name)
        self.before = self.workspace / 'original'
        self.before.mkdir()
        self.put(self.before, 'changed.qml', b'old')
        self.put(self.before, 'drift.qml', b'locally modified')
        self.put(self.before, 'mode.py', b'pass')
        self.put(self.before, 'untracked.qml', b'existing upstream file')
        self.put(self.before, 'caelestia/reference.qml', b'reference')
        self.put(self.before, 'scripts/__pycache__/cached.pyc', b'cache')
        records = []
        for name, content in [('changed.qml', b'old'), ('drift.qml', b'upstream'),
                              ('missing.qml', b'historical'), ('restored.qml', b'exact repair'),
                              ('mode.py', b'pass')]:
            records.append({'path': name, 'introduced': '01',
                            'sha256': release.sha(content), 'mode': 0o644})
        self.put(self.before, release.STACK,
                 release.json_bytes({'cycle': '34', 'files': records}))
        self.baseline = self.workspace / 'recovered'
        shutil.copytree(self.before, self.baseline)
        self.put(self.baseline, 'restored.qml', b'exact repair')
        self.put(self.baseline, 'docs/cycle-33-manifest.json', b'{"cycle":"33"}')
        self.live = self.workspace / 'live'
        shutil.copytree(self.baseline, self.live)
        self.put(self.live, 'changed.qml', b'new')
        self.put(self.live, 'new.qml', b'new source')
        self.put(self.live, 'mode.py', b'pass', mode=0o755)
        self.put(self.live, 'caelestia/reference.qml', b'ignored edit')
        self.put(self.live, 'scripts/__pycache__/cached.pyc', b'ignored cache edit')

    @staticmethod
    def put(root, name, data, mode=0o644):
        path = root / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_bytes(data)
        path.chmod(mode)

    def generate(self):
        return release.generate(self.live, self.baseline, '35', self.before)

    def materialize(self):
        inventory, manifest, warnings = self.generate()
        self.put(self.live, release.STACK, release.json_bytes(inventory))
        self.put(self.live, release.manifest_name('35'), release.json_bytes(manifest))
        return inventory, manifest, warnings

    def archive(self):
        self.materialize()
        archive = self.workspace / 'cycle.tar.gz'
        release.pack(self.live, '35', archive)
        return archive

    def test_exact_diff_and_preserved_inventory(self):
        inventory, manifest, warnings = self.generate()
        entries = {x['path']: x for x in manifest['files']}
        self.assertEqual(set(entries), {'changed.qml', 'mode.py', 'new.qml', 'restored.qml',
                                       'docs/cycle-33-manifest.json', release.STACK})
        self.assertIsNone(entries['restored.qml']['before'])
        self.assertEqual(entries['mode.py']['before'], entries['mode.py']['after'])
        self.assertEqual(entries['mode.py']['after_mode'], 0o755)
        index = {x['path']: x for x in inventory['files']}
        self.assertEqual(index['new.qml']['introduced'], '35')
        self.assertEqual(index['restored.qml']['introduced'], '01')
        self.assertEqual(index['drift.qml']['sha256'], release.sha(b'upstream'))
        self.assertEqual(index['missing.qml']['sha256'], release.sha(b'historical'))
        self.assertNotIn(release.STACK, index)
        self.assertNotIn(release.manifest_name('35'), index)
        self.assertEqual(set(warnings), {'inherited drifted inventory path: drift.qml',
                                         'inherited missing inventory path: missing.qml'})
        self.assertEqual((self.live / release.STACK).read_bytes(),
                         (self.baseline / release.STACK).read_bytes())
        self.assertFalse((self.live / release.manifest_name('35')).exists())

    def test_archive_reproducible_and_matches_actual_before_after(self):
        inventory, manifest, warnings = self.materialize()
        self.assertEqual(self.generate(), (inventory, manifest, warnings))
        a, b = self.workspace / 'a.tar.gz', self.workspace / 'b.tar.gz'
        self.assertEqual(release.pack(self.live, '35', a), release.pack(self.live, '35', b))
        self.assertEqual(a.read_bytes(), b.read_bytes())
        self.assertEqual(release.verify_archive(a, self.before, self.live), len(manifest['files']))
        with self.assertRaisesRegex(ValueError, 'before fingerprint'):
            release.verify_archive(a, self.baseline, self.live)
        self.put(self.live, 'omitted.qml', b'a change absent from the manifest')
        with self.assertRaisesRegex(ValueError, 'omits or adds'):
            release.verify_archive(a, self.before, self.live)

    def rewrite(self, original, transform):
        target = self.workspace / 'tampered.tar.gz'
        with tarfile.open(original, 'r:gz') as tar:
            members = [(m, tar.extractfile(m).read()) for m in tar]
        with target.open('wb') as raw:
            with gzip.GzipFile(filename='', fileobj=raw, mode='wb', mtime=0) as compressed:
                with tarfile.open(fileobj=compressed, mode='w', format=tarfile.USTAR_FORMAT) as tar:
                    for member, data in transform(members):
                        member.size = len(data)
                        tar.addfile(member, io.BytesIO(data))
        return target

    def test_archive_rejects_tampered_payload(self):
        archive = self.archive()
        bad = self.rewrite(archive, lambda pairs: [
            (m, b'tampered' if m.name == 'quickshell/changed.qml' else d) for m, d in pairs])
        with self.assertRaisesRegex(ValueError, 'after fingerprint'):
            release.verify_archive(bad)

    def test_archive_checks_gzip_footer_and_tar_padding(self):
        archive = self.archive()
        original = archive.read_bytes()
        archive.write_bytes(original[:-4])
        with self.assertRaises(EOFError):
            release.verify_archive(archive)
        raw = gzip.decompress(original)
        archive.write_bytes(gzip.compress(raw[:-1] + b'X', mtime=0))
        with self.assertRaisesRegex(ValueError, 'end padding'):
            release.verify_archive(archive)

    def test_archive_rejects_missing_extra_duplicate_and_traversal_members(self):
        archive = self.archive()
        for label, edit, error in [
            ('missing', lambda pairs: pairs[1:], 'members do not match'),
            ('duplicate', lambda pairs: pairs + [pairs[-1]], 'duplicate archive member'),
            ('extra', lambda pairs: pairs + [(tarfile.TarInfo('quickshell/z'), b'extra')],
             'members do not match'),
            ('traversal', lambda pairs: pairs + [(tarfile.TarInfo('quickshell/../outside'), b'')],
             'unsafe release path'),
        ]:
            with self.subTest(label=label):
                # TarInfo defaults to 0644, zero owners and timestamp.
                bad = self.rewrite(archive, edit)
                with self.assertRaisesRegex(ValueError, error):
                    release.verify_archive(bad)

    def test_refuses_deletions_and_unrecognized_recovery(self):
        (self.live / 'changed.qml').unlink()
        with self.assertRaisesRegex(ValueError, 'cannot remove'):
            self.generate()
        self.put(self.live, 'changed.qml', b'new')
        self.put(self.baseline, 'restored.qml', b'not exact')
        with self.assertRaisesRegex(ValueError, 'recovery does not match'):
            self.generate()

    def test_refuses_symlink_and_inventory_conflict(self):
        (self.live / 'link.qml').symlink_to(self.before / 'changed.qml')
        with self.assertRaisesRegex(ValueError, 'symlink'):
            self.generate()
        (self.live / 'link.qml').unlink()
        self.put(self.live, release.STACK, b'{}')
        with self.assertRaisesRegex(ValueError, 'live inventory differs'):
            self.generate()

    def test_adopts_drift_and_retires_only_already_absent_paths(self):
        inventory, manifest, warnings = release.generate(
            self.live, self.baseline, '35', self.before, adopt_local=True,
            retire=[('missing.qml', 'historical source unavailable')])
        indexed = {entry['path']: entry for entry in inventory['files']}
        retired = {entry['path']: entry for entry in inventory['retired']}
        self.assertNotIn('missing.qml', indexed)
        self.assertEqual(retired['missing.qml']['reason'], 'historical source unavailable')
        self.assertEqual(indexed['drift.qml']['sha256'], release.sha(b'locally modified'))
        self.assertEqual(warnings, [])
        self.put(self.live, release.STACK, release.json_bytes(inventory))
        self.put(self.live, release.manifest_name('35'), release.json_bytes(manifest))
        archive = self.workspace / 'retired.tar.gz'
        release.pack(self.live, '35', archive)
        self.assertEqual(release.verify_archive(archive, self.before, self.live),
                         len(manifest['files']))

    def test_refuses_retirement_of_a_present_path(self):
        with self.assertRaisesRegex(ValueError, 'present in baseline or live tree'):
            release.generate(self.live, self.baseline, '35', self.before,
                             retire=[('changed.qml', 'not a deletion')])

    def test_pack_rejects_live_changes_and_keeps_existing_archive(self):
        archive = self.archive()
        saved = archive.read_bytes()
        self.put(self.live, 'changed.qml', b'concurrent edit')
        with self.assertRaisesRegex(ValueError, 'live after fingerprint'):
            release.pack(self.live, '35', archive)
        self.assertEqual(archive.read_bytes(), saved)


if __name__ == '__main__':
    unittest.main()
