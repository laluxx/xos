"""A pinned optional builder works without altering the host's Nix services."""
import os
import unittest
from unittest.mock import patch

from xos.backend import nix_command
from xos.config import ROOT


class ContainerTests(unittest.TestCase):
    def test_builder_has_a_hard_memory_limit_and_cannot_use_swap(self):
        from xos.backend import container_prefix
        with patch('xos.parallel.available_memory_mib', return_value=8192):
            command = container_prefix()
        self.assertIn('--memory=3072m', command)
        self.assertIn('--memory-swap=3072m', command)

    def test_builder_preserves_half_of_available_memory_and_refuses_pressure(self):
        from xos.backend import container_prefix
        with patch('xos.parallel.available_memory_mib', return_value=2048):
            command = container_prefix()
            self.assertIn('--memory=1024m', command)
        with patch('xos.parallel.available_memory_mib', return_value=512):
            with self.assertRaisesRegex(ValueError, 'memory'):
                container_prefix()

    def test_optimisation_is_confined_to_the_private_store_and_never_gc(self):
        from xos.backend import optimise_cache
        with patch('xos.backend.selected_builder',return_value='container'), \
             patch('xos.process.run_logged',return_value=0) as run:
            self.assertEqual(optimise_cache(),0)
            command=run.call_args.args[0]
            self.assertEqual(command[:3],['docker','run','--rm'])
            self.assertEqual(command[-2:],['store','optimise'])
            self.assertNotIn('gc',command)
        with patch('xos.backend.selected_builder',return_value='native'), \
             patch('xos.process.run_logged') as run:
            with self.assertRaises(ValueError):optimise_cache()
            run.assert_not_called()
    def test_export_reports_only_images_from_this_build(self):
        import subprocess
        import tempfile
        from pathlib import Path
        from xos.backend import export_container_iso
        with tempfile.TemporaryDirectory() as temporary:
            state = Path(temporary)
            (state / "images").mkdir()
            (state / "images/xos-pixel-old.iso").write_bytes(b"old image")
            result = state / "result-iso"
            result.symlink_to("/nix/store/current-core-image")
            def docker(command, **kwargs):
                if command[1] == "cp":
                    (Path(command[-1]) / "xos-core.iso").write_bytes(b"current image")
                return subprocess.CompletedProcess(command, 0, stdout="container-id\n")
            with patch("xos.backend.subprocess.run", side_effect=docker):
                images = export_container_iso(result, state)
            self.assertEqual([path.name for path in images], ["xos-core.iso"])
            self.assertEqual(images[0].read_bytes(), b"current image")
            self.assertTrue((state / "images/xos-pixel-old.iso").exists())

    def test_container_is_explicit_and_pinned(self):
        with patch.dict(os.environ, {"XOS_BUILDER": "container"}):
            command = nix_command()
        self.assertEqual(command[:3], ["docker", "run", "--rm"])
        self.assertTrue(any("nixos/nix@sha256:" in arg for arg in command))
        self.assertNotIn("--privileged", command)
        self.assertNotIn("/var/run/docker.sock", " ".join(command))
        self.assertIn("readonly", " ".join(command))

    def test_native_is_default(self):
        with patch.dict(os.environ, {"XOS_BUILDER": "native"}):
            self.assertEqual(nix_command()[0], "nix")

    def test_unknown_builder_rejected(self):
        with patch.dict(os.environ, {"XOS_BUILDER": "unknown"}):
            with self.assertRaises(ValueError):
                nix_command()

    def test_auto_falls_back_when_native_store_is_unavailable(self):
        import subprocess
        from xos.backend import selected_builder
        with patch.dict(os.environ, {"XOS_BUILDER": "auto"}), patch("xos.backend.shutil.which", return_value="tool"):
            with patch("xos.backend.subprocess.run", side_effect=[subprocess.CompletedProcess([], 1), subprocess.CompletedProcess([], 0)]):
                self.assertEqual(selected_builder(), "container")

    def test_auto_prefers_a_working_native_store(self):
        import subprocess
        from xos.backend import selected_builder
        with patch.dict(os.environ, {"XOS_BUILDER": "auto"}), patch("xos.backend.shutil.which", return_value="tool"):
            with patch("xos.backend.subprocess.run", return_value=subprocess.CompletedProcess([], 0)):
                self.assertEqual(selected_builder(), "native")


if __name__ == "__main__":
    unittest.main()
