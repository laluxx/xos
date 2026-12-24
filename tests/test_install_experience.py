"""Declarative installer experience: Monad owns layout, prompts, phases and log colors."""
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from xos.config import ROOT


class DeclarationTests(unittest.TestCase):
    def test_monad_declares_the_disk_account_prompts_and_colors(self):
        from xos.installer import policy
        data=policy()
        self.assertEqual([(v['label'],v['filesystem'],v['mount']) for v in data['layout']],
                         [('XOS_EFI','vfat','/boot'),('XOS_ROOT','ext4','/')])
        self.assertEqual(data['account'],{'name':'l','minimum_password':1})
        self.assertEqual([p['kind'] for p in data['prompts']],['choice','network','secret','confirm'])
        self.assertTrue(all(p['title'] for p in data['phases']))
        self.assertTrue({r['tone'] for r in data['rules']} <= {t['id'] for t in data['tones']})

    def test_inconsistent_declarations_fail_closed(self):
        from xos.installer import policy, validate_policy
        good=policy()
        def change(**kw): return json.loads(json.dumps(good)) | kw
        for bad in (change(layout=[]), change(layout=[good['layout'][1]]),
                    change(layout=[good['layout'][0]|{'mount':'/boot; reboot'},good['layout'][1]]),
                    change(layout=[good['layout'][0]|{'filesystem':'zfs'},good['layout'][1]]),
                    change(layout=[good['layout'][0]|{'gib':0},good['layout'][1]]),
                    change(phases=[p|{'weight':50} for p in good['phases']]),
                    change(prompts=[p for p in good['prompts'] if p['kind'] != 'confirm']),
                    change(tones=[{'id':'muted','color':'red'}]),
                    change(rules=[{'kind':'starts','text':'x','tone':'undeclared'}]),
                    change(account={'name':'root','minimum_password':8}),
                    change(account={'name':'l','minimum_password':0})):
            with self.assertRaises(ValueError): validate_policy(bad)

    def test_installed_system_mounts_the_declared_layout(self):
        source=(ROOT/'nix/disk.nix').read_text()
        self.assertIn('../installer.json',source)
        self.assertNotIn('by-label/XOS_ROOT',source)
        self.assertIn('hardware.enableAllHardware = true',source)


class LogTests(unittest.TestCase):
    def test_partition_table_is_rendered_from_the_declaration(self):
        from xos.laptop import partition_table
        from xos.installer import policy
        self.assertEqual(partition_table(policy()['layout']),
            'label: gpt\nsize=1GiB, type=U, name=XOS_EFI\ntype=L, name=XOS_ROOT\n')

    def test_lines_are_cleaned_and_toned_by_declared_rules(self):
        from xos.laptop import clean, tone
        from xos.installer import policy
        rules=policy()['rules']
        path="copying path '/nix/store/"+'a'*32+"-libgpg-error-1.61' to 'local'..."
        self.assertEqual(clean(path),'+ libgpg-error-1.61')
        self.assertEqual(clean('\x1b[31merror:\x1b[0m no space\x07'),'error: no space')
        self.assertIsNone(clean('  /nix/store/'+'a'*32+'-listing'))
        for text,expected in [('+ libgpg-error-1.61','package'),('==> Partition','phase'),
                              ('$ sfdisk /dev/x','command'),('error: no space','danger'),
                              ('mkfs: warning: odd','warning'),('warning: retrying (curl error: timeout)','warning'),('ok: UEFI firmware','success'),('plain','muted')]:
            self.assertEqual(tone(text,rules),expected,text)

    def test_stream_publishes_live_output_and_measured_copies(self):
        from xos import laptop
        with tempfile.TemporaryDirectory() as tmp, patch.object(laptop,'RUNTIME',Path(tmp)):
            log=laptop.Journal()
            log.phase('realize-system'); log.total=2
            store='/nix/store/'+'a'*32
            log.stream(['sh','-c',f"echo \"copying path '{store}-one' to 'local'...\"; echo \"copying path '{store}-two' to 'local'...\" >&2"])
            row=json.loads((Path(tmp)/'laptop.json').read_text())
            self.assertEqual(row['measured'],{'done':2,'total':2})
            self.assertEqual([e['text'] for e in row['log'][-2:]],['+ one','+ two'])
            self.assertEqual(row['log'][-1]['tone'],'package')
            self.assertIn('+ two',(Path(tmp)/'install.log').read_text())
            with self.assertRaisesRegex(ValueError,'sh exited 3'): log.stream(['sh','-c','echo "error: broken"; exit 3'])
            self.assertIn({'tone':'danger','text':'error: broken'},
                          [{k:e[k] for k in ('tone','text')} for e in json.loads((Path(tmp)/'laptop.json').read_text())['log']])

    def test_green_bar_follows_measured_work_and_ends_only_when_complete(self):
        from xos.laptop import status
        values=[status('installing',[],4,'realize-system',measured={'done':done,'total':100})['percent'] for done in (0,50,100)]
        self.assertEqual(values,sorted(set(values)))
        self.assertLess(status('installing',[],8,'ready-to-reboot')['percent'],100)
        self.assertEqual(status('complete',[],8,'ready-to-reboot')['percent'],100)

    def test_stdin_is_never_logged(self):
        from xos import laptop
        with tempfile.TemporaryDirectory() as tmp, patch.object(laptop,'RUNTIME',Path(tmp)):
            log=laptop.Journal(); log.stream(['sh','-c','cat >/dev/null'],input='l:$6$secret')
            self.assertNotIn('$6$',(Path(tmp)/'laptop.json').read_text()+(Path(tmp)/'install.log').read_text())


class RecoveryTests(unittest.TestCase):
    def test_every_excluded_disk_has_a_reason(self):
        from xos.laptop import excluded
        base=dict(path='/dev/sda',type='disk',size=256*1024**3,model='M',tran='sata',rm=False,ro=False,
                  mountpoints=[None],serial='S',wwn=None,**{'maj:min':'8:0'})
        self.assertIsNone(excluded(base))
        for change,word in (({'tran':'usb'},'USB'),({'rm':True},'removable'),({'size':1},'32 GiB'),
                            ({'mountpoints':['/iso']},'in use'),({'children':[{'type':'crypt'}]},'in use'),
                            ({'ro':True},'read-only'),({'serial':None},'identity')):
            self.assertIn(word,excluded(base|change))

    def test_failure_can_return_to_review(self):
        from xos import laptop
        with tempfile.TemporaryDirectory() as tmp, patch.object(laptop,'RUNTIME',Path(tmp)), \
             patch.object(laptop,'lsblk',return_value=[]):
            laptop.publish(laptop.status('failed',[],message='sfdisk exited 1'))
            laptop.handle({'action':'refresh'},{})
            self.assertEqual(json.loads((Path(tmp)/'laptop.json').read_text())['state'],'review')

    def test_refresh_cannot_interrupt_an_installation(self):
        from xos import laptop
        with tempfile.TemporaryDirectory() as tmp, patch.object(laptop,'RUNTIME',Path(tmp)):
            laptop.publish(laptop.status('installing',[],4,'realize-system'))
            with self.assertRaises(ValueError): laptop.handle({'action':'refresh'},{})

    def test_install_is_acknowledged_before_the_long_running_work(self):
        from xos import laptop
        order=[]
        with tempfile.TemporaryDirectory() as tmp, patch.object(laptop,'RUNTIME',Path(tmp)), \
             patch.object(laptop,'inventory',return_value=[]), patch.object(laptop,'validate_request',return_value={}), \
             patch.object(laptop,'password_hash',return_value='$6$x'), \
             patch.object(laptop,'install',side_effect=lambda *_:order.append('install')):
            laptop.publish(laptop.status('review',[]))
            laptop.handle({'action':'install','password':'fixture password'},{},lambda:order.append('ack'))
        self.assertEqual(order,['ack','install'])

    def test_known_wifi_and_bluetooth_devices_follow_the_owner(self):
        from xos.laptop import carry_connections
        with tempfile.TemporaryDirectory() as tmp:
            live,target=Path(tmp)/'live',Path(tmp)/'target'
            profile=live/'etc/NetworkManager/system-connections/Home.nmconnection'
            profile.parent.mkdir(parents=True); profile.write_text('psk=fixture'); profile.chmod(0o600)
            pairing=live/'var/lib/bluetooth/AA/BB/info'; pairing.parent.mkdir(parents=True); pairing.write_text('key')
            pairing.chmod(0o600)
            self.assertEqual(carry_connections(live,target),2)
            for path in (profile,pairing):
                copied=target/path.relative_to(live)
                self.assertEqual(copied.read_text(),path.read_text())
                self.assertEqual(copied.stat().st_mode&0o777,0o600)
            self.assertEqual((target/'var/lib/bluetooth').stat().st_mode&0o777,0o700)
            self.assertEqual(carry_connections(Path(tmp)/'absent',target),0)

    def test_unsupported_boot_is_explained_in_the_island(self):
        from xos import laptop
        with tempfile.TemporaryDirectory() as tmp, patch.object(laptop,'RUNTIME',Path(tmp)):
            laptop.publish_blocked(ValueError('Boot this USB in UEFI mode'))
            row=json.loads((Path(tmp)/'laptop.json').read_text())
        self.assertEqual((row['state'],row['message']),('blocked','Boot this USB in UEFI mode'))


if __name__ == '__main__': unittest.main()
