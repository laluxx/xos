"""The download page exposes recorded artifacts and never invents measurements."""
import hashlib
import json
import os
import shutil
import signal
import socket
import subprocess
import tempfile
import time
import unittest
import urllib.request
from pathlib import Path

from xos.config import ROOT
from xos.website import byte_range, release_catalog, release_downloads


class WebsiteTests(unittest.TestCase):
    def test_native_byte_length_counts_utf8_representation_bytes(self):
        from xos.monad import compile_module, configured_compiler
        if configured_compiler() is None:
            self.skipTest('Monad compiler unavailable')
        source = 'import Data.String\nmodule Main\nshow (byte-length "Aλ🙂")\n'
        self.assertEqual(compile_module('profiles.mon', source=source), 7)

    def test_native_http_serves_complete_assets_without_suffix_copying(self):
        from xos.monad import configured_compiler
        from xos.website import build_native_site
        from xos.webtest import browser_environment
        if configured_compiler() is None:
            self.skipTest('Monad compiler unavailable')
        with socket.socket() as reservation:
            reservation.bind(('127.0.0.1', 0))
            port = reservation.getsockname()[1]
        executable = build_native_site(port)
        opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
        url = f'http://127.0.0.1:{port}'
        with tempfile.TemporaryDirectory(prefix='xos-http-test-') as temporary:
            process = subprocess.Popen([str(executable)], start_new_session=True,
                env=browser_environment(Path(temporary)), stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
            try:
                deadline = time.monotonic() + 10
                while True:
                    try:
                        with opener.open(url + '/health', timeout=1) as response:
                            self.assertEqual(response.status, 200)
                        break
                    except OSError:
                        if process.poll() is not None or time.monotonic() >= deadline:
                            self.fail('native HTTP server did not become ready')
                        time.sleep(0.05)
                # The 40 KB catalogue took ~9 s before the byte-count fix.
                # Two seconds leaves ample margin for the bounded native path.
                for route, path in (('/profiles.json', ROOT / 'profiles.json'),
                                    ('/app.js', ROOT / 'website/app.js')):
                    with opener.open(url + route, timeout=2) as response:
                        body = response.read()
                        self.assertEqual(body, path.read_bytes())
                        self.assertEqual(int(response.headers['Content-Length']), len(body))
            finally:
                try:
                    os.killpg(process.pid, signal.SIGTERM)
                    process.wait(timeout=3)
                except subprocess.TimeoutExpired:
                    os.killpg(process.pid, signal.SIGKILL)
                    process.wait()

    def test_native_profile_export_preserves_parent_services(self):
        from xos.monad import compile_module, configured_compiler
        from xos.profiles import profile_by_id
        if configured_compiler() is None or shutil.which('node') is None:
            self.skipTest('Monad compiler and Node are required for export compilation')
        parent = profile_by_id('pixel')
        # Run the actual presentation code without a DOM. Its startup fetches
        # remain pending; export is a pure function of the selected parent.
        script = '''
const fs = require('node:fs');
const vm = require('node:vm');
const input = JSON.parse(fs.readFileSync(0, 'utf8'));
const context = {fetch: () => new Promise(() => {}), input, exported: null};
vm.runInNewContext(input.javascript + '\\nstate.source = input.source; exported = forkDeclaration(input.parent, "export-test", "Export test", ["gdb"]);', context);
process.stdout.write(context.exported);
'''
        result = subprocess.run(['node', '-e', script], input=json.dumps({
            'javascript': (ROOT / 'website/app.js').read_text(),
            'source': (ROOT / 'profiles.mon').read_text(), 'parent': parent,
        }), text=True, capture_output=True, timeout=15)
        self.assertEqual(result.returncode, 0, result.stderr)
        catalogue = compile_module('profiles.mon', source=result.stdout)
        child = next(p for p in catalogue['profiles'] if p['id'] == 'export-test')
        self.assertEqual(child['manifest']['services'], parent['manifest']['services'])
        self.assertEqual(child['manifest']['machine'], parent['manifest']['machine'])
        self.assertEqual(child['ancestry'], ['core', 'pixel', 'export-test'])
        self.assertIn('gdb', {p['nix'] for p in child['manifest']['packages']})

    def test_native_html_uses_valid_void_elements(self):
        from xos.monad import compile_module, configured_compiler
        if configured_compiler() is None:
            self.skipTest("Monad compiler unavailable")
        source = 'import Web.HTML\nimport XOS.System\nmodule Main\nshow (json-string (render-html (element "br" (list) (list))))\n'
        self.assertEqual(compile_module("profiles.mon", source=source), "<br>")

    def test_native_website_compiles_with_pinned_core(self):
        from xos.monad import configured_compiler
        from xos.website import build_native_site
        if configured_compiler() is None:
            self.skipTest("Monad compiler unavailable")
        executable = build_native_site(18819)
        self.assertTrue(executable.is_file())

    def test_native_monad_page_and_server(self):
        self.assertIn("import Web.HTML", (ROOT / "XOS/WebPage.mon").read_text())
        self.assertIn("import Web.Server", (ROOT / "website/Server.mon").read_text())

    def test_no_releases_means_no_downloads(self):
        with tempfile.TemporaryDirectory() as directory:
            self.assertEqual(release_catalog(Path(directory)), [])
            self.assertEqual(release_downloads(Path(directory)), {})

    def test_only_verified_existing_images_are_downloadable(self):
        with tempfile.TemporaryDirectory() as directory:
            state = Path(directory)
            image = state / "images/xos-pixel-test.iso"
            image.parent.mkdir()
            image.write_bytes(b"test ISO bytes")
            digest = hashlib.sha256(image.read_bytes()).hexdigest()
            (state / "releases").mkdir()
            record = {"schema": 1, "profile": "pixel", "path": str(image), "sha256": digest,
                      "bytes": image.stat().st_size, "build_seconds": 1.2, "source_sha256": "a" * 64}
            (state / "releases/pixel.json").write_text(json.dumps(record))
            releases = release_catalog(state)
            self.assertEqual(len(releases), 1)
            self.assertEqual(releases[0]["profile"], "pixel")
            self.assertNotIn("path", releases[0])
            self.assertIsNone(releases[0]["boot_seconds"])
            self.assertTrue(release_downloads(state))
            image.write_bytes(b"corrupt")
            self.assertEqual(release_catalog(state), [])

    def test_build_evidence_registers_the_actual_image(self):
        from unittest.mock import patch
        from xos.backend import record_release, selected_manifest
        with tempfile.TemporaryDirectory() as directory:
            state = Path(directory)
            image = state / "images/xos-pixel-test.iso"
            image.parent.mkdir()
            image.write_bytes(b"emitted image")
            digest = hashlib.sha256(image.read_bytes()).hexdigest()
            with patch("xos.backend.state_dir", return_value=state):
                record_release(image, selected_manifest(), digest, 2.5, "native")
            record = json.loads((state / ("releases/"+selected_manifest()["profile"]+".json")).read_text())
            self.assertEqual(record["bytes"], len(b"emitted image"))
            self.assertEqual(record["sha256"], digest)
            self.assertEqual(record["build_seconds"], 2.5)
            self.assertEqual(record["verification"], {})
            self.assertEqual(len(release_catalog(state)), 1)

    def test_downloads_cannot_expose_arbitrary_files(self):
        with tempfile.TemporaryDirectory() as directory:
            state = Path(directory)
            (state / "releases").mkdir()
            (state / "releases/bad.json").write_text(json.dumps({
                "schema": 1, "profile": "pixel", "path": "/etc/passwd", "sha256": "0" * 64,
                "bytes": 1, "source_sha256": "a" * 64}))
            self.assertEqual(release_downloads(state), {})

    def test_byte_ranges(self):
        self.assertEqual(byte_range(None, 100), (0, 99))
        self.assertEqual(byte_range("bytes=10-20", 100), (10, 20))
        self.assertEqual(byte_range("bytes=10-", 100), (10, 99))
        self.assertEqual(byte_range("bytes=-10", 100), (90, 99))
        for value in ["bytes=100-", "bytes=20-10", "bytes=1-2,4-5", "not-a-range", "bytes=-0"]:
            with self.subTest(value=value), self.assertRaises(ValueError):
                byte_range(value, 100)

    def test_make_serve_is_a_public_target(self):
        import subprocess
        result = subprocess.run(["make", "--dry-run", "serve"], cwd=ROOT, capture_output=True, text=True, timeout=5)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn("serve", result.stdout)


if __name__ == "__main__":
    unittest.main()
