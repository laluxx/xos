"""Profiles are resolved by Monad; consumers only validate emitted data."""
import unittest

from xos.config import ROOT
from xos.profiles import load_profiles, profile_by_id
from xos.monad import compile_module, configured_compiler


class ProfileTests(unittest.TestCase):
    def test_real_monad_preserves_package_roots_through_inheritance(self):
        compiler = configured_compiler()
        if compiler is None:
            self.skipTest("Monad compiler unavailable")
        catalogue = compile_module("profiles.mon", compiler=compiler)
        packages = {p["id"]: {item["nix"] for item in p["manifest"]["packages"]}
                    for p in catalogue["profiles"]}
        self.assertEqual(len(packages["core"]), 8)
        self.assertGreater(len(packages["pixel"]), 80)
        self.assertEqual(packages["forge"] - packages["pixel"], {"cmake", "gdb", "strace"})
        self.assertEqual(packages["studio"] - packages["pixel"], {"blender", "audacity"})
        self.assertEqual(len(packages["quiet"]), 18)

    def test_pixel_is_the_owners_desktop_and_the_default(self):
        catalogue = load_profiles()
        self.assertEqual(catalogue["default"], "pixel")
        self.assertNotIn("personal", [profile["id"] for profile in catalogue["profiles"]])
        for name in ("pixel", "forge", "studio"):
            self.assertTrue({"personal", "network", "bluetooth", "audio"}
                            <= set(profile_by_id(name)["manifest"]["services"]), name)

    def test_bash_with_its_commands_replaces_fish_everywhere(self):
        for profile in load_profiles()["profiles"]:
            packages = {p["nix"] for p in profile["manifest"]["packages"]}
            self.assertNotIn("fish", packages)
            self.assertIn("bashInteractive", packages)
        pixel = {p["nix"] for p in profile_by_id("pixel")["manifest"]["packages"]}
        # Commands called by the captured .bashrc functions and aliases.
        self.assertTrue({"lsd", "eza", "dust", "lf", "fzf", "gh", "unzip", "p7zip", "xrandr", "xos.pokeget"} <= pixel)
        self.assertNotIn("programs.fish", (ROOT / "nix/desktop.nix").read_text())
        self.assertFalse((ROOT / "personal/home/.config/fish").exists())
        self.assertTrue((ROOT / "personal/home/.bashrc").is_file())

    def test_default_profile_and_unique_ids(self):
        profiles = load_profiles()
        ids = [profile["id"] for profile in profiles["profiles"]]
        self.assertEqual(len(ids), len(set(ids)))
        self.assertIn(profiles["default"], ids)

    def test_pixel_is_descended_from_core(self):
        profile = profile_by_id("pixel")
        self.assertEqual(profile["ancestry"], ["core", "pixel"])
        self.assertTrue(profile["manifest"]["desktop"])

    def test_forge_inherits_desktop_and_adds_developer_tools(self):
        pixel = {p["nix"] for p in profile_by_id("pixel")["manifest"]["packages"]}
        forge = {p["nix"] for p in profile_by_id("forge")["manifest"]["packages"]}
        self.assertTrue(pixel <= forge)
        self.assertTrue({"gdb", "strace", "cmake"} <= forge)

    def test_core_has_no_desktop(self):
        self.assertFalse(profile_by_id("core")["manifest"]["desktop"])

    def test_quiet_profile_does_not_enable_audio(self):
        self.assertNotIn("audio", profile_by_id("quiet")["manifest"]["services"])

    def test_unknown_profile_rejected(self):
        with self.assertRaisesRegex(ValueError, "unknown profile"):
            profile_by_id("../../other")

    def test_real_monad_rejects_missing_parent(self):
        compiler = configured_compiler()
        if compiler is None:
            self.skipTest("Monad compiler unavailable")
        source = (ROOT / "profiles.mon").read_text().replace('"forge" "Forge" "pixel"', '"forge" "Forge" "missing-parent"')
        with self.assertRaisesRegex(ValueError, "Monad"):
            compile_module("profiles.mon", compiler=compiler, source=source)

    def test_real_monad_rejects_cycles(self):
        compiler = configured_compiler()
        if compiler is None:
            self.skipTest("Monad compiler unavailable")
        source = (ROOT / "profiles.mon").read_text().replace('"core" "Core" ""', '"core" "Core" "forge"')
        with self.assertRaisesRegex(ValueError, "Monad"):
            compile_module("profiles.mon", compiler=compiler, source=source)


if __name__ == "__main__":
    unittest.main()
