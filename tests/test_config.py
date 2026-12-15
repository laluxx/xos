"""The manifest and imports are the portable, reviewed source of truth."""
import copy
import json
import tempfile
import unittest
from pathlib import Path

from xos.config import ROOT, load_manifest, render, validate_manifest


class ManifestTests(unittest.TestCase):
    def setUp(self):
        self.manifest = load_manifest()

    def test_identity(self):
        self.assertEqual(self.manifest["name"], "XOS")
        self.assertEqual(self.manifest["system"], "x86_64-linux")

    def test_required_desktop(self):
        attrs = {p["nix"] for p in self.manifest["packages"]}
        self.assertTrue({"hyprland", "quickshell", "kitty", "emacs-pgtk"} <= attrs)

    def test_invalid_manifests(self):
        for field, value in [("name", ""), ("system", "../../bad"),
                             ("version", "latest"), ("schema", 42),
                             ("packages", []), ("theme", {})]:
            with self.subTest(field=field):
                data = copy.deepcopy(self.manifest)
                data[field] = value
                with self.assertRaises(ValueError):
                    validate_manifest(data)

    def test_duplicate_packages_rejected(self):
        self.manifest["packages"].append(self.manifest["packages"][0])
        with self.assertRaises(ValueError):
            validate_manifest(self.manifest)

    def test_invalid_attributes_rejected(self):
        for attr in ["hello; reboot", "../kitty", "", "foo..bar"]:
            with self.subTest(attr=attr):
                data = copy.deepcopy(self.manifest)
                data["packages"][0]["nix"] = attr
                with self.assertRaises(ValueError):
                    validate_manifest(data)

    def test_all_theme_colors_are_hex(self):
        for key in self.manifest["theme"]:
            data = copy.deepcopy(self.manifest)
            data["theme"][key] = "red; exec bad"
            with self.subTest(key=key), self.assertRaises(ValueError):
                validate_manifest(data)

    def test_missing_manifest_has_useful_error(self):
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaisesRegex(ValueError, "manifest"):
                load_manifest(Path(directory))

    def test_render_replaces_colors_and_keeps_other_syntax(self):
        self.assertEqual(render("@accent@ $HOME {x}", {"accent": "#abcdef"}),
                         "#abcdef $HOME {x}")

    def test_render_rejects_unknown_placeholders(self):
        with self.assertRaisesRegex(ValueError, "missing"):
            render("@missing@", {})

    def test_dependency_inventory_is_checked_in(self):
        data = json.loads((ROOT / "dependencies.json").read_text())
        self.assertEqual(data["schema"], 1)
        self.assertTrue(data["system"])
        self.assertIn("emacs", data)
        self.assertIn("detected", data)


if __name__ == "__main__":
    unittest.main()
