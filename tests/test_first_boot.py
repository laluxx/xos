"""A small stick installs a small system; the desktop downloads itself after the reboot."""
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

from xos.config import ROOT

STORE='/nix/store/'+'a'*32+'-nixos-system-xos-Pixel'


class FirstBootTests(unittest.TestCase):
    def setUp(self):
        # Tests run on somebody's computer: never reach its real clock.
        from xos import wifi
        for name,value in (('clock_right',False),('clock_moved',False)):
            patcher=patch.object(wifi,name,value); patcher.start(); self.addCleanup(patcher.stop)
        patcher=patch.object(wifi,'set_clock',return_value=(True,False)); self.clock=patcher.start(); self.addCleanup(patcher.stop)
        self.set_clock=patcher.temp_original

    def test_a_missing_clock_tool_never_stops_the_download(self):
        from xos import wifi
        self.clock.side_effect=FileNotFoundError('hwclock')
        self.assertFalse(wifi.correct_clock())
        self.assertFalse(wifi.clock_right,'it is tried again later')

    def test_monad_declares_the_download_and_the_question_it_may_need(self):
        from xos.installer import policy
        data=policy()
        self.assertEqual(data['schema'],3)
        self.assertEqual([row['id'] for row in data['finish']],['online','download','activate','restart'])
        self.assertEqual(sum(row['weight'] for row in data['finish']),100)
        self.assertEqual(data['caches'],['https://cache.nixos.org'])
        self.assertIn(('network','offline'),[(row['kind'],row['ask']) for row in data['prompts']])

    def test_unsafe_caches_are_refused(self):
        from xos.installer import policy, validate_policy
        for caches in ([],['http://cache.nixos.org'],['https://cache.nixos.org?trusted=1'],['https://a b']):
            with self.assertRaises(ValueError): validate_policy(policy() | {'caches':caches})

    def test_download_only_trusts_the_carried_cache_and_signed_paths(self):
        from xos.firstboot import realise
        args=realise(STORE,Path('/var/lib/xos/cache'),['https://cache.nixos.org'])
        self.assertEqual(args[:3],['nix-store','--realise',STORE])
        self.assertEqual(args[args.index('substituters')+1],'file:///var/lib/xos/cache?trusted=1 https://cache.nixos.org')
        self.assertNotIn('require-sigs',args)
        self.assertEqual(args[args.index('max-jobs')+1],'0','the laptop must never start compiling')

    def test_interrupted_download_waits_and_resumes(self):
        from xos import firstboot, laptop
        with tempfile.TemporaryDirectory() as tmp, patch.object(laptop,'RUNTIME',Path(tmp)):
            calls=[]
            def stream(self,args,input=None):
                calls.append(args)
                if len(calls) == 1: raise ValueError('nix-store exited 1')
            with patch.object(laptop.Journal,'stream',stream), patch.object(firstboot,'plan',return_value=(4,'9 MiB',9*2**20)), \
                 patch.object(firstboot,'online',return_value=True), patch.object(firstboot.time,'sleep'):
                firstboot.download(laptop.Journal('finish'),{'system':STORE},['https://cache.nixos.org'])
            self.assertEqual(len(calls),2)
            row=json.loads((Path(tmp)/'laptop.json').read_text())
            self.assertEqual(row['state'],'installing')
            self.assertEqual([p['id'] for p in row['phases']],['online','download','activate','restart'])

    def test_bar_follows_received_data_and_never_goes_back_after_a_retry(self):
        from xos import firstboot
        received=[1000]
        with patch.object(firstboot,'received',lambda:received[0]):
            meter=firstboot.Meter()
            meter.begin(100*2**20); received[0]+=30*2**20
            self.assertEqual(meter(),{'done':30,'total':100,'unit':'MiB'})
            # Retry: 80 MiB remain, because a partial package is fetched again.
            meter.begin(80*2**20)
            self.assertEqual(meter()['done'],30)
            received[0]+=50*2**20
            self.assertEqual(meter()['done'],70)
            received[0]+=900*2**20
            self.assertEqual(meter()['done'],100)

    def test_quiet_download_still_moves_the_bar(self):
        from xos import laptop
        with tempfile.TemporaryDirectory() as tmp, patch.object(laptop,'RUNTIME',Path(tmp)):
            log=laptop.Journal('finish'); values=iter(range(1,100))
            log.phase('download'); log.meter=lambda:{'done':next(values),'total':100,'unit':'MiB'}
            before=json.loads((Path(tmp)/'laptop.json').read_text())['percent']
            log.stream(['sleep','2.5'])
            self.assertGreater(json.loads((Path(tmp)/'laptop.json').read_text())['measured']['done'],1)
            self.assertGreaterEqual(json.loads((Path(tmp)/'laptop.json').read_text())['percent'],before)

    def test_plan_counts_what_is_left(self):
        from xos.firstboot import plan
        text='these 3 paths will be fetched (12.5 MiB download, 40.0 MiB unpacked):\n  /nix/store/x\n'
        with patch('xos.firstboot.subprocess.run',return_value=subprocess.CompletedProcess([],0,'',text)):
            self.assertEqual(plan(STORE,Path('/c'),['https://x']),(3,'12.5 MiB',13107200))
        with patch('xos.firstboot.subprocess.run',return_value=subprocess.CompletedProcess([],0,'','')):
            self.assertEqual(plan(STORE,Path('/c'),['https://x']),(0,'',0))

    def test_wifi_secret_stays_out_of_arguments_and_logs(self):
        from xos import wifi
        with tempfile.TemporaryDirectory() as tmp:
            calls=[]
            def run(args,**kw): calls.append(args); return subprocess.CompletedProcess(args,0,'','')
            networks=[{'ssid':'Home; net','signal':70,'security':'WPA2'}]
            with patch.object(wifi,'CONNECTIONS',Path(tmp)), patch.object(wifi.subprocess,'run',run), \
                 patch.object(wifi,'scan',return_value=networks):
                wifi.join('Home; net','secret pass')
                files=list(Path(tmp).iterdir())
                self.assertEqual(len(files),1); self.assertEqual(files[0].stat().st_mode&0o777,0o600)
                text=files[0].read_text()
                self.assertIn('psk=secret pass',text); self.assertIn('key-mgmt=wpa-psk',text)
                self.assertNotIn('secret pass',json.dumps(calls))
                for bad in ('short','new\nline secret'):
                    with self.assertRaises(ValueError): wifi.join('Home; net',bad)
                with self.assertRaises(ValueError): wifi.join('Unknown','secret pass')

    def test_a_saved_network_is_joined_before_anything_is_asked(self):
        from xos import wifi
        seen=[{'ssid':'Home','signal':70,'security':'WPA2'},{'ssid':'Cafe','signal':50,'security':''}]
        early=wifi.view(False,'',['Home'],seen,5)
        self.assertEqual((early['joining'],early['networks']),('Home',[]))
        late=wifi.view(False,'',['Home'],seen,wifi.GRACE+1)
        self.assertEqual((late['joining'],[(n['ssid'],n['saved']) for n in late['networks']]),('',[('Home',True),('Cafe',False)]))
        self.assertEqual(wifi.view(False,'',[],seen,5)['joining'],'')
        done=wifi.view(True,'Home',['Home'],seen,5)
        self.assertEqual((done['online'],done['ssid'],done['joining'],done['networks']),(True,'Home','',[]))

    def test_a_known_network_needs_no_password_and_is_saved_once(self):
        from xos import wifi
        calls=[]
        def run(command,**options): calls.append(command); return subprocess.CompletedProcess(command,0,'','')
        with tempfile.TemporaryDirectory() as tmp, patch.object(wifi,'CONNECTIONS',Path(tmp)), patch.object(wifi.subprocess,'run',run), \
             patch.object(wifi,'scan',return_value=[{'ssid':'Home','signal':70,'security':'WPA2'}]):
            wifi.join('Home','first pass'); self.assertEqual(wifi.saved(),['Home'])
            wifi.join('Home',''); self.assertEqual(len(list(Path(tmp).iterdir())),1)
            self.assertIn('first pass',next(Path(tmp).iterdir()).read_text())
            wifi.join('Home','second pass'); self.assertEqual(len(list(Path(tmp).iterdir())),1)
            self.assertIn('second pass',next(Path(tmp).iterdir()).read_text())

    def test_the_password_field_closes_when_the_password_was_right(self):
        qml=(ROOT/'desktop/installer/shell.qml').read_text()
        self.assertIn('else if (root.sent === "wifi") root.network = ""',qml)
        self.assertIn('net.online === false && joining === ""',qml)

    def test_a_wrong_hardware_clock_is_corrected_before_downloading(self):
        # The owner's laptop starts in May 2023, when no current certificate is valid.
        from xos import wifi
        self.clock.side_effect=self.set_clock
        now=wifi.FLOOR+5000000; calls=[]
        def run(command,**options): calls.append(command); return subprocess.CompletedProcess(command,0,'no\n','')
        with patch.object(wifi.subprocess,'run',run), patch.object(wifi,'network_time',return_value=now), patch.object(wifi.time,'sleep'):
            with patch.object(wifi.time,'time',return_value=1684110027): self.assertTrue(wifi.correct_clock(patience=0))
            self.assertIn(['date','--utc','--set',f'@{now}'],calls); self.assertIn(['hwclock','--systohc','--utc'],calls)
            calls.clear(); self.assertTrue(wifi.correct_clock()); self.assertEqual(calls,[],'once is enough')
            wifi.clock_right=False
            with patch.object(wifi.time,'time',return_value=now+3): self.assertFalse(wifi.correct_clock(patience=0))
            self.assertFalse([c for c in calls if c[0] == 'date'])
        wifi.clock_right=False
        with patch.object(wifi.subprocess,'run',run), patch.object(wifi,'network_time',return_value=1000), \
             patch.object(wifi.time,'time',return_value=1684110027):
            self.assertFalse(wifi.correct_clock(patience=0),'a server cannot move the clock before this release')

    def test_every_retry_asks_less_of_a_weak_connection(self):
        from xos import firstboot
        def connections(attempt):
            row=firstboot.realise('s','c',['https://x'],attempt); return int(row[row.index('http-connections')+1])
        self.assertGreater(connections(0),connections(1)); self.assertGreater(connections(1),connections(2))
        self.assertEqual(connections(2),connections(9))

    def test_a_failed_download_says_why(self):
        from xos import laptop
        text="warning: unable to download 'https://cache.nixos.org/nar/03hfivyw84q7lbjxqkf.nar.xz': SSL peer certificate or SSH remote key was not OK (60) SSL certificate problem: certificate is not yet valid; retrying in 256 ms (attempt 1/5)"
        self.assertEqual(laptop.readable(text),'warning: trying again · SSL certificate problem: certificate is not yet valid')

    def test_failed_wifi_join_leaves_no_saved_network(self):
        from xos import wifi
        with tempfile.TemporaryDirectory() as tmp:
            def run(args,**kw):
                return subprocess.CompletedProcess(args,1 if 'up' in args else 0,'','secrets were required')
            with patch.object(wifi,'CONNECTIONS',Path(tmp)), patch.object(wifi.subprocess,'run',run), \
                 patch.object(wifi,'scan',return_value=[{'ssid':'Home','signal':70,'security':'WPA2'}]):
                with self.assertRaises(ValueError): wifi.join('Home','secret pass')
                self.assertEqual(list(Path(tmp).iterdir()),[])

    def test_scan_parses_escaped_names_and_keeps_the_strongest(self):
        from xos import wifi
        text='40:WPA2:Home\\:5G\n80:WPA2:Home\\:5G\n:: \n60::Cafe\n30:WPA2 802.1X:Office\n'
        with patch.object(wifi.subprocess,'run',return_value=subprocess.CompletedProcess([],0,text,'')):
            self.assertEqual([(n['ssid'],n['signal']) for n in wifi.scan()],[('Home:5G',80),('Cafe',60)])

    def test_only_signed_public_paths_are_left_off_the_stick(self):
        from xos.carried import served
        info={'/nix/store/a-public':{'signatures':['cache.nixos.org-1:x']},'/nix/store/b-mine':{'signatures':[]},
              '/nix/store/c-other':{'signatures':['someone-1:x']}}
        self.assertEqual(served(info),['a-public'])
        self.assertGreater(len(json.loads((ROOT/'cache.lock.json').read_text())['paths']),1000)

    def test_new_desktop_shows_the_finished_installation_once(self):
        from xos import firstboot, laptop
        with tempfile.TemporaryDirectory() as tmp, patch.object(firstboot,'STATE',Path(tmp)), patch.object(laptop,'RUNTIME',Path(tmp)/'run'):
            firstboot.welcome(); self.assertFalse((Path(tmp)/'run').exists())
            (Path(tmp)/'finish.log').write_text('==> Download your desktop\nok: your desktop is ready\n')
            firstboot.welcome()
            row=json.loads((Path(tmp)/'run/laptop.json').read_text())
            self.assertEqual((row['state'],row['stage'],row['percent']),('complete','finish',100))
            self.assertEqual(row['log'][-1],{'tone':'success','text':'ok: your desktop is ready'})
            (Path(tmp)/'run/laptop.json').unlink(); firstboot.welcome()
            self.assertFalse((Path(tmp)/'run/laptop.json').exists())

    def test_only_a_firmware_that_never_started_the_disk_is_retried(self):
        from xos import laptop_lab
        for codes,expected,starts in (([75,0],0,2),([1],1,1),([124],124,1),([75,75,75],75,3)):
            with patch.object(laptop_lab,'probe',side_effect=codes) as probe:
                self.assertEqual(laptop_lab.attempt(lambda:['qemu'],Path('/d'),Path('/m'),'verify',9),(expected,starts-1))
                self.assertEqual(probe.call_count,starts)

    def test_stick_is_a_minimal_system(self):
        flake=(ROOT/'flake.nix').read_text()
        self.assertIn('./nix/seed.nix',flake); self.assertIn('./nix/installer-iso.nix',flake)
        live=(ROOT/'nix/installer-iso.nix').read_text()
        self.assertNotIn('installation-cd-minimal',live)
        kiosk=(ROOT/'nix/kiosk.nix').read_text()
        self.assertIn('documentation.enable = false',kiosk)
        self.assertIn('environment.systemPackages = [ client ]',kiosk,'PAM replaces the PATH of the kiosk service')
        # Hyprland itself is wanted: a smaller compositor left USB-C screens black.
        for heavy in ('./desktop.nix','./personal.nix','xosPackages.runtime'):
            self.assertNotIn(heavy,kiosk+live+(ROOT/'nix/seed.nix').read_text())


if __name__ == '__main__': unittest.main()
