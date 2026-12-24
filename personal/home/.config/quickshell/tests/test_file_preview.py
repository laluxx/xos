import base64
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
import island_files
import island_preview as preview
import bind_workspace as bindings


class Preview(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.file = self.root / 'sample [text].txt'

    def request(self):
        row = next(r for r in island_files.directory(str(self.root))['entries'] if r['path'] == str(self.file))
        return {'path': row['path'], 'identity': row['identity']}

    def read(self):
        return preview.preview(self.request()['path'], self.request()['identity'])

    def test_exact_snapshot_plain_text_and_utf8_limit(self):
        self.file.write_bytes(b'\xef\xbb\xbf<h1>literal</h1>\n')
        self.assertEqual(self.read(), {'kind':'text','text':'<h1>literal</h1>\n','truncated':False})
        self.file.write_bytes(b'a' * (preview.TEXT_BYTES-1) + '😀'.encode())
        result = self.read()
        self.assertTrue(result['truncated'])
        self.assertEqual(result['text'], 'a' * (preview.TEXT_BYTES-1))

    def test_empty_binary_and_invalid_text(self):
        self.file.touch(); self.assertEqual(self.read()['text'], '')
        for data in (b'a\x00b', b'\x1b[31m', b'\xff\xfe'):
            self.file.write_bytes(data); self.assertEqual(self.read()['kind'], 'unsupported')

    def test_replacement_symlink_and_fifo_rejected(self):
        self.file.write_text('old'); request = self.request()
        self.file.write_text('new content')
        with self.assertRaises(ValueError): preview.preview(**dict(path=request['path'],expected=request['identity']))
        self.file.unlink(); target = self.root / 'target'; target.write_text('private')
        self.file.symlink_to(target)
        self.assertIsNone(self.request()['identity'])
        with self.assertRaises(ValueError): preview.preview(str(self.file),request['identity'])
        self.file.unlink(); os.mkfifo(self.file)
        with self.assertRaises(ValueError): preview.preview(str(self.file),request['identity'])

    def test_change_during_read_rejected(self):
        self.file.write_text('first'); request=self.request()
        original=preview.text_preview
        def changed(stream):
            value=original(stream); self.file.write_text('second'); return value
        with patch.object(preview,'text_preview',side_effect=changed):
            with self.assertRaisesRegex(ValueError,'changed while previewing'):
                preview.preview(request['path'],request['identity'])

    def test_raster_is_resized_and_reencoded_without_metadata(self):
        try: from PIL import Image, PngImagePlugin
        except ImportError: self.skipTest('Pillow unavailable')
        meta = PngImagePlugin.PngInfo(); meta.add_text('secret','not forwarded')
        Image.new('RGB',(1400,700),'red').save(self.file,format='PNG',pnginfo=meta)
        data=self.read(); self.assertEqual(data['kind'],'image')
        self.assertEqual((data['width'],data['height'],data['previewWidth'],data['previewHeight']),(1400,700,960,480))
        with Image.open(io.BytesIO(base64.b64decode(data['png']))) as result:
            self.assertEqual(result.size,(960,480)); self.assertNotIn('secret',result.info)
        with patch.object(preview,'IMAGE_PIXELS',10): self.assertEqual(self.read()['kind'],'unsupported')
        with patch.object(preview,'IMAGE_BYTES',10): self.assertEqual(self.read()['kind'],'unsupported')

    def test_worker_emits_json_for_invalid_input(self):
        result=subprocess.run([sys.executable,preview.__file__,'{}'],capture_output=True,text=True,check=True,timeout=5)
        self.assertEqual(json.loads(result.stdout)['kind'],'error')


class Bindings(unittest.TestCase):
    def test_free_native_installed_conflicting_chords(self):
        tool='/usr/bin/qs'
        self.assertEqual(bindings.classify([], 'E',tool),'free')
        row={'key':'space','modmask':64,'dispatcher':'global','arg':'shell:launcher'}
        self.assertEqual(bindings.classify([row],'Space',tool),'native')
        self.assertEqual(bindings.classify([{**row,'release':True}],'Space',tool),'conflict')
        self.assertEqual(bindings.classify([{**row,'submap':'resize'}],'Space',tool),'conflict')
        self.assertEqual(bindings.classify([row,row],'Space',tool),'conflict')
        self.assertEqual(bindings.classify([{'keycode':42,'modmask':64}],'E',tool),'conflict')
        owned={'key':'E','modmask':64,'dispatcher':'exec','arg':bindings.base.ipc_command(tool,'open','files')}
        self.assertEqual(bindings.classify([owned],'E',tool),'installed')
        self.assertEqual(bindings.classify([{**owned,'arg':'thunar'}],'E',tool),'conflict')

    def test_expanded_workspace_bank_preserves_occupied_or_repeating_chords(self):
        tool = '/usr/bin/qs'
        for key in ('N', 'P', 'I', 'U', 'W', 'T', 'L', 'A', 'O', 'G', 'Q', 'R', 'C'):
            self.assertEqual(bindings.classify([], key, tool), 'free')
            mask, _, action, _, _ = bindings.BINDINGS[key]
            row = {'key': key, 'modmask': mask, 'dispatcher': 'exec', 'arg': bindings.base.ipc_command(tool, *action)}
            self.assertEqual(bindings.classify([row], key, tool), 'installed')
            self.assertEqual(bindings.classify([{**row, 'repeat': True}], key, tool), 'conflict')
            self.assertEqual(bindings.classify([{**row, 'arg': 'custom'}], key, tool), 'conflict')
