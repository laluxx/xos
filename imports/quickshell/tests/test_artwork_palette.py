import importlib.util
import io
from pathlib import Path
import tempfile
import unittest

SPEC = importlib.util.spec_from_file_location('artwork_palette', Path(__file__).resolve().parents[1] / 'scripts/artwork_palette.py')
module = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(module)
try:
    from PIL import Image
except ImportError:
    Image = None


class SourcePolicy(unittest.TestCase):
    def test_allowlist(self):
        self.assertTrue(module.remote('https://i.scdn.co/image/abc'))
        for url in ('http://i.scdn.co/image/abc', 'https://i.scdn.co.evil.test/a', 'https://i.scdn.co@evil.test/a',
                    'https://user@i.scdn.co/a', 'https://i.scdn.co:444/a', 'https://127.0.0.1/a'):
            self.assertFalse(module.remote(url), url)
            with self.assertRaises(ValueError):
                module.read_source(url)

    def test_local_bounds(self):
        with tempfile.TemporaryDirectory() as d:
            p = Path(d) / 'cover.png'; p.write_bytes(b'example')
            self.assertEqual(module.read_source(p.as_uri()), b'example')
            with self.assertRaises(ValueError): module.read_source(Path(d).as_uri())
            with self.assertRaises(ValueError): module.read_source('file:relative')
            p.write_bytes(b'');
            with self.assertRaises(ValueError): module.read_source(p.as_uri())
            with p.open('wb') as f: f.truncate(module.MAX_BYTES+1)
            with self.assertRaises(ValueError): module.read_source(p.as_uri())


@unittest.skipIf(Image is None, 'optional Pillow unavailable')
class Extraction(unittest.TestCase):
    def image_bytes(self, image):
        data=io.BytesIO(); image.save(data, format='PNG'); return data.getvalue()

    def test_weighted_two_color_image(self):
        im=Image.new('RGB',(48,48),(220,20,80));im.paste((30,180,210),(0,0,12,48))
        rows=module.extract(self.image_bytes(im))
        self.assertAlmostEqual(sum(x['weight'] for x in rows),1)
        self.assertEqual(rows[0],{'rgb':[220,20,80],'weight':.75})
        self.assertEqual(rows[1],{'rgb':[30,180,210],'weight':.25})

    def test_transparent_and_invalid(self):
        im=Image.new('RGBA',(12,12),(255,0,0,0)); self.assertEqual(module.extract(self.image_bytes(im)),[])
        im.paste((0,255,0,255),(0,0,6,12));self.assertEqual(module.extract(self.image_bytes(im)),[{'rgb':[0,255,0],'weight':1}])
        with self.assertRaises(OSError): module.extract(b'invalid image')
