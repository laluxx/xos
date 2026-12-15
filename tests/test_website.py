"""The download page exposes recorded artifacts and never invents measurements."""
import hashlib
import json
import tempfile
import unittest
from pathlib import Path

from xos.config import ROOT
from xos.website import byte_range, release_catalog, release_downloads


class WebsiteTests(unittest.TestCase):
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
