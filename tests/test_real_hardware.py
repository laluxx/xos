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

    def fixture(self,root,drivers):
        device=root/'sys/devices/pci0000:00'; (root/'sys/module').mkdir(parents=True)
        for driver in drivers:
            device=device/('dev-'+driver); device.mkdir(parents=True)
            (root/'sys/module'/driver).mkdir(); (root/'sys/drivers'/driver).mkdir(parents=True)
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

    def test_installer_screen_never_depends_on_a_graphics_driver(self):
        kiosk=(ROOT/'nix/kiosk.nix').read_text()
        self.assertIn('"nomodeset"',kiosk)
        self.assertIn('firmwareGraphics',kiosk)
        self.assertIn('OnFailure',kiosk,'a screen that cannot start must explain itself')
        # Only the driverless test VM may opt out.
        for name in ('seed.nix','installer-iso.nix'):
            self.assertNotIn('firmwareGraphics = false',(ROOT/'nix'/name).read_text())

    def test_errors_reach_the_laptop_screen_and_not_a_serial_port(self):
        for name in ('disk.nix','seed.nix','installer-iso.nix','kiosk.nix','laptop-target.nix'):
            text=(ROOT/'nix'/name).read_text()
            self.assertNotIn('console=ttyS0',text,name); self.assertNotIn('journal+console',text,name)
        self.assertIn('ConditionVirtualization = "vm"',(ROOT/'nix/vm-serial.nix').read_text())


if __name__ == '__main__': unittest.main()
