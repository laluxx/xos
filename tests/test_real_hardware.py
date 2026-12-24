"""What a virtual laptop cannot show: the installed system must find a real disk."""
import json
from pathlib import Path
import tempfile
import unittest

from xos.config import ROOT


class RealHardwareTests(unittest.TestCase):
    def test_installed_system_carries_laptop_storage_drivers(self):
        source=(ROOT/'nix/disk.nix').read_text()
        # vmd: Intel laptops place the NVMe disk behind it since 2020.
        for driver in ('vmd','nvme','ahci','sdhci_pci','sdhci_acpi','mmc_block','rtsx_pci_sdmmc','ufshcd_pci'):
            self.assertIn(f'"{driver}"',source)

    def fixture(self,root,drivers,builtin=()):
        device=root/'sys/devices/pci0000:00'; (root/'sys/module').mkdir(parents=True)
        for driver in drivers:
            device=device/('dev-'+driver); device.mkdir(parents=True)
            (root/'sys/module'/driver).mkdir()
            # The kernel gives only loadable modules a state.
            if driver not in builtin: (root/'sys/module'/driver/'initstate').write_text('live\n')
            (root/'sys/drivers'/driver).mkdir(parents=True)
            (root/'sys/drivers'/driver/'module').symlink_to(root/'sys/module'/driver)
            (device/'driver').symlink_to(root/'sys/drivers'/driver)
        block=root/'sys/class/block'; block.mkdir(parents=True); (device/'block/nvme0n1').mkdir(parents=True)
        (block/'nvme0n1').symlink_to(device/'block/nvme0n1')

    def test_a_disk_the_installed_system_cannot_start_from_is_never_erased(self):
        from xos.laptop import check_drivers
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp).resolve(); self.fixture(root,['vmd','nvme'])
            carried=root/'drivers'
            carried.write_text('nvme\nahci\n')
            with self.assertRaisesRegex(ValueError,'vmd'): check_drivers('nvme0n1',carried,root/'sys')
            carried.write_text('nvme\nvmd\n')
            self.assertEqual(check_drivers('nvme0n1',carried,root/'sys'),['nvme','vmd'])

    def test_a_driver_inside_the_kernel_is_never_missing(self):
        # The owner's laptop: an Intel NVMe disk behind an ordinary PCIe port.
        from xos.laptop import check_drivers
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp).resolve(); self.fixture(root,['pcieportdrv','nvme'],builtin=['pcieportdrv'])
            carried=root/'drivers'; carried.write_text('nvme\n')
            self.assertEqual(check_drivers('nvme0n1',carried,root/'sys'),['nvme'])
        self.assertIn('pcie-root-port',(ROOT/'xos/laptop_lab.py').read_text())

    def test_the_desktop_waits_until_the_graphics_drivers_are_ready(self):
        # On the owner's laptop Hyprland started 0.2 s after its two GPUs appeared and aborted.
        for name in ('kiosk.nix','laptop-target.nix'):
            self.assertIn('udevadm settle --timeout=10',(ROOT/'nix'/name).read_text(),name)

    def test_installer_lights_every_screen_like_the_first_live_image(self):
        kiosk=(ROOT/'nix/kiosk.nix').read_text()
        # A USB-C screen can hang off a second graphics chip. That needs the
        # real drivers with their firmware, and a compositor that copies to it.
        self.assertNotIn('"nomodeset"',kiosk)
        for firmware in ('i915','xe','amdgpu','radeon','nvidia'): self.assertRegex(kiosk,rf'\b{firmware}\b')
        self.assertIn('hardware.graphics.enable = lib.mkForce true',kiosk)
        self.assertIn('mirror = first.name',(ROOT/'nix/kiosk.lua').read_text())
        self.assertIn('OnFailure',kiosk,'a screen that cannot start must explain itself')

    def test_laptop_test_has_a_second_graphics_chip_and_looks_at_it(self):
        from xos.laptop_lab import lit
        text=(ROOT/'xos/laptop_lab.py').read_text()
        self.assertIn('virtio-gpu-pci,id=second',text); self.assertIn('The second screen is black',text)
        import struct,zlib
        def png(raw): return b'\x89PNG\r\n\x1a\n'+struct.pack('>I',len(z:=zlib.compress(raw)))+b'IDAT'+z+b'0000'
        self.assertFalse(lit(png(bytes(9000)))); self.assertTrue(lit(png(bytes(range(256))*40)))

    def test_a_failed_start_leaves_a_log_on_the_stick_and_text_on_screen(self):
        self.assertIn('./recorder.nix',(ROOT/'nix/installer-iso.nix').read_text())
        recorder=(ROOT/'nix/recorder.nix').read_text(); script=(ROOT/'nix/recorder.sh').read_text()
        self.assertIn('boot.initrd.systemd.services.xos-recorder',recorder)
        self.assertIn('systemd.services.xos-screen-watch',recorder)
        # Only a stick that our writer stamped is ever written to.
        self.assertIn('XOS_STICK_LOG_V1',script); self.assertIn('XOS_STICK_LOG_V1',(ROOT/'nix/write-stick.sh').read_text())
        self.assertLess(script.index('XOS_STICK_LOG_V1'),script.index('dd of='))

    def test_ready_means_the_installer_window_was_drawn(self):
        # The compositor's unit is active even when it has no display.
        text=(ROOT/'nix/installer-iso.nix').read_text()
        self.assertLess(text.index("-g 'Configuration Loaded'"),text.index('XOS_LIVE_READY_V1'))

    def test_stick_log_is_split_into_its_parts(self):
        from xos.stick import MIB, sections
        raw=bytearray(12*MIB); raw[:16]=b'XOS_STICK_LOG_V1'
        raw[MIB:MIB+5]=b'early'; raw[4*MIB:4*MIB+4]=b'live'
        self.assertEqual(sections(bytes(raw)),{'early start':'early','installer':'live','installed system':''})
        with self.assertRaises(ValueError): sections(bytes(12*MIB))

    def test_errors_reach_the_laptop_screen_and_not_a_serial_port(self):
        for name in ('disk.nix','seed.nix','installer-iso.nix','kiosk.nix','laptop-target.nix'):
            text=(ROOT/'nix'/name).read_text()
            self.assertNotIn('console=ttyS0',text,name); self.assertNotIn('journal+console',text,name)
        self.assertIn('ConditionVirtualization = "vm"',(ROOT/'nix/vm-serial.nix').read_text())


if __name__ == '__main__': unittest.main()
