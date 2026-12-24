"""Writing a stick erases one exact USB device and nothing else."""
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from xos.config import ROOT

STICK='usb-Samsung_Flash_Drive_FIT_0371425010001071-0:0'


class WriteStickTests(unittest.TestCase):
    def test_only_a_whole_usb_stick_by_identity_is_accepted(self):
        from xos.stick import command
        args=command(Path('/i/x.iso'),'a'*64,STICK)
        self.assertEqual(args[:3],['pkexec','bash','-c'])
        self.assertEqual(args[-3:],['/i/x.iso','a'*64,STICK])
        for bad in ('/dev/sdd','sdd',STICK+'-part1','ata-Samsung_SSD_870-0:0','../sdc','usb-a b-0:0'):
            with self.assertRaises(ValueError): command(Path('/i/x.iso'),'a'*64,bad)

    def test_unqualified_images_never_reach_a_stick(self):
        from xos import stick
        with patch.object(stick,'archive',side_effect=ValueError('No completed UEFI installation')), \
             patch.object(stick.subprocess,'run') as run:
            with self.assertRaises(ValueError): stick.write(STICK)
            run.assert_not_called()

    def test_the_verified_stick_is_remembered_and_only_that_one(self):
        from xos import stick
        with tempfile.TemporaryDirectory() as tmp:
            kept=Path(tmp)/('a'*64); kept.mkdir(); (kept/'x.iso').touch()
            with patch('xos.backend.state_dir',return_value=Path(tmp)), patch.object(stick,'archive',return_value=kept), \
                 patch.object(stick.subprocess,'run',return_value=subprocess.CompletedProcess([],1)) as run:
                with self.assertRaisesRegex(ValueError,'identity'): stick.write('last')
                self.assertEqual(stick.write(STICK),1)
                with self.assertRaisesRegex(ValueError,'identity'): stick.write('last')
                run.return_value=subprocess.CompletedProcess([],0)
                self.assertEqual(stick.write(STICK),0)
                self.assertEqual(stick.write('last'),0)
                self.assertEqual(run.call_args.args[0][-1],STICK)

    def test_script_rechecks_the_device_and_orders_writes(self):
        text=(ROOT/'nix/write-stick.sh').read_text()
        for check in ('$tran == usb','$type == disk','$rm == 1','is mounted','image hash differs','readback differs'):
            self.assertIn(check,text)
        first=text.index('if=/dev/zero'); body=text.index('skip=$start'); boot=text.index('bs=$M count=1 oflag=direct conv=fsync,notrunc')
        self.assertTrue(first < body < boot < text.index('reading back') < text.index('power-off'))

    def test_script_refuses_a_disk_that_is_not_there(self):
        with tempfile.NamedTemporaryFile() as image:
            code=subprocess.run(['bash',str(ROOT/'nix/write-stick.sh'),image.name,'0'*64,'usb-absent-0:0'],capture_output=True,text=True)
            self.assertNotEqual(code.returncode,0); self.assertNotIn('verified',code.stdout)


if __name__ == '__main__': unittest.main()
