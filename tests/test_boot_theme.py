"""The boot menu is part of the desktop: themed, short and quiet."""
import unittest

from xos.config import ROOT


class BootThemeTests(unittest.TestCase):
    def test_live_menu_uses_the_theme_and_starts_by_itself(self):
        iso=(ROOT/'nix/iso.nix').read_text()
        self.assertNotIn('grubTheme = null', iso)
        self.assertIn('boot.loader.timeout = lib.mkForce 5', iso)
        theme=(ROOT/'nix/boot-theme/theme.txt').read_text()
        self.assertIn('boot_menu', theme)
        self.assertIn('selected_item_pixmap_style', theme)
        self.assertEqual(theme.count('id = "__timeout__"'), 2)

    def test_splash_is_visible_and_failures_reach_the_laptop_screen(self):
        for name in ('disk.nix',):
            text=(ROOT/'nix'/name).read_text()
            self.assertIn('"plymouth.ignore-serial-consoles"', text)
            self.assertIn('"plymouth.use-simpledrm=1"', text, 'The splash must not wait for the GPU driver')
            self.assertIn('"console=tty0"', text)

    def test_stick_starts_in_plain_text(self):
        # A splash hid where a real laptop stopped.
        text=(ROOT/'nix/installer-iso.nix').read_text()
        self.assertIn('boot.plymouth.enable = lib.mkForce false',text)
        self.assertNotIn('"quiet"',text); self.assertNotIn('plymouth.use-simpledrm',text)

    def test_installed_system_boots_without_a_menu(self):
        self.assertIn('boot.loader.timeout = 0', (ROOT/'nix/disk.nix').read_text())


if __name__ == '__main__':
    unittest.main()
