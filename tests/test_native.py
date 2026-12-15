"""Local compatibility builds are source-pinned and never install system libraries."""
import json
import unittest
from pathlib import Path
from unittest.mock import patch

from xos.config import ROOT
from xos.native import native_library, source_spec


class NativeTests(unittest.TestCase):
    def test_source_has_exact_hash(self):
        spec = source_spec()
        self.assertRegex(spec["sha256"], r"^[0-9a-f]{64}$")
        self.assertIn("/v0.16.0", spec["url"])

    def test_library_never_installed_into_host(self):
        self.assertFalse(native_library().is_relative_to("/usr"))
        self.assertFalse(native_library().is_relative_to("/nix"))
        self.assertFalse(native_library().is_relative_to(ROOT))

    def test_patch_clamps_advertised_protocol_versions(self):
        text = (ROOT / "patches/aquamarine-wayland-versions.patch").read_text()
        self.assertIn("std::min(version, 6u)", text)
        self.assertIn("std::min(version, 9u)", text)


if __name__ == "__main__":
    unittest.main()
