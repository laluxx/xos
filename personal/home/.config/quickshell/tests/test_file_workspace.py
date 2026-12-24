import os
from pathlib import Path
import sys
import tempfile
import unittest
from unittest.mock import patch
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import island_file_ops as ops
import island_files


class Workspace(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.addCleanup(self.tmp.cleanup)
        self.root = Path(self.tmp.name)
        self.src = self.root / 'src'; self.src.mkdir()
        self.dst = self.root / 'dst'; self.dst.mkdir()

    def run_op(self, action, folder, paths=(), name=''):
        return ops.perform(dict(action=action, directory=str(folder), paths=list(map(str, paths)), name=name,
                                identities={str(p): ops.identity(Path(p).lstat()) for p in paths}))

    def test_create_and_rename_no_overwrite(self):
        self.assertTrue(self.run_op('mkdir', self.src, name='folder')['ok'])
        self.assertTrue(self.run_op('touch', self.src, name='a')['ok'])
        (self.src / 'b').write_text('original')
        self.assertFalse(self.run_op('rename', self.src, [self.src / 'a'], 'b')['ok'])
        self.assertEqual((self.src / 'b').read_text(), 'original')
        self.assertTrue(self.run_op('rename', self.src, [self.src / 'a'], 'c')['ok'])
        self.assertFalse((self.src / 'a').exists())
        with self.assertRaises(ValueError): self.run_op('touch', self.src, name='../escape')

    def test_copy_batch_partial_and_symlink_identity(self):
        a = self.src / 'a'; a.write_text('hello')
        b = self.src / 'b'; b.symlink_to('a')
        (self.dst / 'a').write_text('keep')
        result = self.run_op('copy', self.dst, [a,b])
        self.assertFalse(result['ok']); self.assertEqual(result['done'], [str(b)])
        self.assertEqual(os.readlink(self.dst / 'b'), 'a')
        self.assertEqual((self.dst / 'a').read_text(), 'keep')
        self.assertEqual(a.read_text(), 'hello')

    def test_copy_tree_rejects_fifo_and_cleans_staging(self):
        folder = self.src / 'folder'; folder.mkdir()
        (folder / 'a').write_text('text'); os.mkfifo(folder / 'pipe')
        self.assertFalse(self.run_op('copy', self.dst, [folder])['ok'])
        self.assertEqual(list(self.dst.iterdir()), [])
        self.assertFalse(self.run_op('copy', folder, [self.src])['ok'])

    def test_move_and_dangling_destination(self):
        a = self.src / 'a'; a.touch()
        (self.dst / 'a').symlink_to('missing')
        self.assertFalse(self.run_op('move', self.dst, [a])['ok']); self.assertTrue(a.exists())
        (self.dst / 'a').unlink()
        self.assertTrue(self.run_op('move', self.dst, [a])['ok']); self.assertFalse(a.exists())

    def test_cross_device_move_does_not_copy_or_delete(self):
        import errno
        a = self.src / 'a'; a.write_text('preserve')
        with patch.object(ops, 'rename_new', side_effect=OSError(errno.EXDEV, 'cross device')):
            self.assertFalse(self.run_op('move', self.dst, [a])['ok'])
        self.assertEqual(a.read_text(), 'preserve')
        self.assertFalse((self.dst / 'a').exists())

    def test_nested_copy_publishes_directory(self):
        folder = self.src / 'folder'; folder.mkdir()
        (folder / 'a').write_text('data'); (folder / 'link').symlink_to('a')
        self.assertTrue(self.run_op('copy', self.dst, [folder])['ok'])
        self.assertEqual((self.dst / 'folder' / 'a').read_text(), 'data')
        self.assertEqual(os.readlink(self.dst / 'folder' / 'link'), 'a')

    def test_trash_uses_gio_and_never_unlinks(self):
        a = self.src / 'a'; a.touch()
        with patch.object(ops.subprocess, 'run', side_effect=FileNotFoundError('no gio')) as run:
            self.assertFalse(self.run_op('trash', self.src, [a])['ok'])
            self.assertEqual(run.call_args.args[0], ['gio','trash','--',str(a)])
        self.assertTrue(a.exists())
        self.assertFalse(self.run_op('trash', self.dst, [a])['ok'])

    def test_sort_and_details(self):
        a = self.src / 'a'; a.write_bytes(b'a')
        b = self.src / 'b'; b.write_bytes(b'12345')
        (self.src / 'folder').mkdir()
        os.utime(a, (100,100)); os.utime(b, (200,200))
        for order in ['modified','size']:
            rows = island_files.directory(str(self.src), sort=order)['entries']
            self.assertEqual([r['name'] for r in rows], ['folder','b','a'])
            self.assertEqual(rows[1]['size'], 5)
            self.assertEqual(rows[1]['modified'], 200)

    def test_replaced_source_cannot_be_renamed_moved_copied_or_trashed(self):
        p = self.src / 'a'; p.write_text('original')
        snapshot = ops.identity(p.lstat())
        p.rename(self.src / 'saved'); p.write_text('replacement')
        for action in ('rename', 'move', 'copy', 'trash'):
            folder = self.src if action in ('rename','trash') else self.dst
            req = dict(action=action, directory=str(folder), paths=[str(p)],
                       name='new', identities={str(p): snapshot})
            with patch.object(ops.subprocess, 'run') as trash:
                result = ops.perform(req)
                self.assertFalse(result['ok']); self.assertEqual(result['done'], [])
                self.assertIn('Source changed', result['errors'][0]['message'])
                trash.assert_not_called()
            self.assertEqual(p.read_text(), 'replacement')
        self.assertEqual(list(self.dst.iterdir()), [])

    def test_worker_refuses_missing_or_malformed_operand_identity(self):
        p = self.src / 'a'; p.touch()
        req = dict(action='move', directory=str(self.dst), paths=[str(p)], name='')
        for value in (None, {}, {str(p): ['1']}, {str(p): ops.identity(p.lstat()), '/extra': ops.identity(p.lstat())}):
            with self.assertRaisesRegex(ValueError, 'source snapshot'):
                ops.perform(dict(req, identities=value))
        self.assertTrue(p.exists())

    def test_snapshot_identity_covers_files_directories_and_symlinks(self):
        (self.src / 'a').touch(); (self.src / 'folder').mkdir(); (self.src / 'link').symlink_to('a')
        rows = island_files.directory(str(self.src))['entries']
        self.assertEqual(len(rows), 3)
        for row in rows:
            self.assertEqual(row['operationIdentity'], ops.identity(Path(row['path']).lstat()))
            self.assertEqual(row['identity'] is not None, row['name'] == 'a')
