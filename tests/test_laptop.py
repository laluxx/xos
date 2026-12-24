"""Physical installer guards: all portable tests use inventory/process fixtures."""
import copy
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch


def disk(**changes):
    return dict(path='/dev/nvme0n1',type='disk',size=256*1024**3,model='Laptop SSD',
                tran='nvme',rm=False,ro=False,mountpoints=[None],serial='DEVICE-ONE',
                wwn='wwn-one',**{'maj:min':'259:0'}) | changes


class LaptopInstallerTests(unittest.TestCase):
    def test_only_internal_identified_unmounted_disks_are_eligible(self):
        from xos.laptop import targets
        good=disk()
        for bad in (disk(tran='usb'),disk(rm=True),disk(ro=True),disk(serial='',wwn=''),
                    disk(mountpoints=['/iso']),disk(children=[{'mountpoints':['/']}]),
                    disk(type='part'),disk(size=1),disk(path='/dev/../etc/passwd')):
            self.assertEqual(targets([bad]),[])
        self.assertEqual(targets([good])[0]['path'],good['path'])

    def test_the_carried_cache_is_copied_completely_on_every_core(self):
        from xos.laptop import copy_tree
        with tempfile.TemporaryDirectory() as tmp:
            source=Path(tmp)/'cache'; (source/'nar').mkdir(parents=True); (source/'nix-cache-info').write_text('StoreDir: /nix/store\n')
            for index in range(40): (source/'nar'/str(index)).write_bytes(bytes([index])*5000)
            (source/'linked').symlink_to('nar'); copy_tree(source,Path(tmp)/'copy')
            files=lambda root:{str(p.relative_to(root)):p.read_bytes() for folder in ('.','nar','linked') for p in (root/folder).iterdir() if p.is_file()}
            self.assertEqual(files(source),files(Path(tmp)/'copy'))
            with self.assertRaises(OSError): copy_tree(source,Path(tmp)/'missing'/'copy')

    def test_identity_change_cannot_authorize_erasure(self):
        from xos.laptop import targets, select
        first=targets([disk()])[0]
        self.assertEqual(select(first['id'], targets([disk()]))['path'],'/dev/nvme0n1')
        for changed in (disk(serial='OTHER'),disk(size=128*1024**3),disk(**{'maj:min':'259:1'})):
            with self.assertRaises(ValueError): select(first['id'],targets([changed]))

    def test_request_requires_exact_target_erase_ack_and_password(self):
        from xos.laptop import validate_request, targets
        rows=targets([disk()]); request={'action':'install','target':rows[0]['id'],
                                       'erase':True,'password':'a test password'}
        self.assertEqual(validate_request(request,rows)['id'],rows[0]['id'])
        self.assertEqual(validate_request(request|{'password':'x'},rows)['id'],rows[0]['id'],'the owner accepts one letter')
        for change in ({'erase':False},{'target':'unknown'},{'password':''},
                       {'password':'new\nline password'},{'script':'rm -rf /'}):
            with self.assertRaises(ValueError): validate_request(request|change,rows)

    def test_host_can_never_start_the_live_engine(self):
        from xos.laptop import live_guard
        with tempfile.TemporaryDirectory() as tmp, patch('xos.laptop.subprocess.run') as run:
            with self.assertRaises(ValueError): live_guard(Path(tmp))
            run.assert_not_called()

    def test_live_marker_accepts_the_actual_read_only_nixos_etc_layout(self):
        from xos.laptop import live_guard
        import subprocess
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            source=root/'nix/store/config/live-installer.json'; source.parent.mkdir(parents=True)
            record={'system':'/nix/store/'+'a'*32+'-nixos-system-xos-27.05'}
            source.write_text(json.dumps(record))
            marker=root/'etc/xos/live-installer.json'; marker.parent.mkdir(parents=True); marker.symlink_to(source)
            (root/'sys/firmware/efi').mkdir(parents=True)
            with patch('xos.laptop.os.geteuid',return_value=0), \
                 patch('xos.installer.policy',return_value={'physical_execution':True}), \
                 patch('xos.laptop.subprocess.run',return_value=subprocess.CompletedProcess([],0,'tmpfs\n','')):
                self.assertEqual(live_guard(root),record)

    def test_disabled_physical_policy_rejects_live_execution(self):
        from xos.laptop import live_guard
        with tempfile.TemporaryDirectory() as tmp:
            root=Path(tmp)
            marker=root/'etc/xos/live-installer.json';marker.parent.mkdir(parents=True)
            marker.write_text(json.dumps({'system':'/nix/store/'+'a'*32+'-nixos-system-xos-27.05'}))
            with patch('xos.laptop.os.geteuid',return_value=0), \
                 patch('xos.installer.policy',return_value={'physical_execution':False}), \
                 patch('xos.laptop.subprocess.run') as run:
                with self.assertRaises(ValueError): live_guard(root)
                run.assert_not_called()

    def test_installed_readiness_marker_is_framed_after_a_serial_login_prompt(self):
        import subprocess
        from xos.config import ROOT
        source=(ROOT/'nix/laptop-target.nix').read_text()
        line=next(line.strip() for line in source.splitlines() if 'printf' in line and 'XOS_LAPTOP_BOOTED_V1' in line)
        line=line.replace('/dev/ttyS0','/dev/stdout')
        observed=subprocess.run(['bash','-c',"printf 'xos login: '; "+line],capture_output=True,check=True).stdout.splitlines()
        self.assertIn(b'XOS_LAPTOP_BOOTED_V1',observed)

    def test_password_hashing_uses_stdin_never_argv(self):
        from xos.laptop import password_hash
        import subprocess
        with patch('xos.laptop.subprocess.run',return_value=subprocess.CompletedProcess([],0,'$6$fixture$hash\n','')) as run:
            self.assertEqual(password_hash('a test password'),'$6$fixture$hash')
            self.assertNotIn('a test password',json.dumps(run.call_args.args))
            self.assertEqual(run.call_args.kwargs['input'],'a test password')

    def test_island_status_has_no_credentials_or_reboot_timer(self):
        from xos.laptop import status
        row=status('complete',targets=[],completed=8,phase='ready-to-reboot')
        self.assertEqual(row['reboot'],'offer')
        row.pop('prompts'); row.pop('minimum_password')
        self.assertNotIn('password',json.dumps(row))
        self.assertNotIn('countdown',row)

    def test_completed_install_cannot_be_submitted_twice(self):
        from xos import laptop
        with tempfile.TemporaryDirectory() as tmp:
            runtime=Path(tmp)
            (runtime/'laptop.json').write_text(json.dumps({'state':'complete'}))
            with patch.object(laptop,'RUNTIME',runtime),patch.object(laptop,'inventory') as inventory:
                with self.assertRaises(ValueError): laptop.handle({'action':'install'}, {})
                inventory.assert_not_called()


if __name__ == '__main__': unittest.main()
