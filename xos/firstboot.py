"""First boot of the small system: download the locked desktop, then become it.

Every finished path stays in the store, so an interruption only costs the
paths that were in flight. The carried cache holds what no public cache has.
"""
import json
from pathlib import Path
import re
import shutil
import subprocess
import sys
import threading
import time

from . import laptop, wifi
from .wifi import online

STATE=Path('/var/lib/xos')


def options(cache, caches, attempt=0):
    # A weak connection drops many parallel downloads; every retry asks for fewer.
    connections,jobs=((25,16),(8,6),(3,3))[min(attempt,2)]
    return ['--option','substituters',' '.join([f'file://{cache}?trusted=1',*caches]),
            '--option','max-jobs','0','--option','connect-timeout','10','--option','stalled-download-timeout','30',
            '--option','download-attempts','5','--option','http-connections',str(connections),'--option','max-substitution-jobs',str(jobs),
            '--option','narinfo-cache-negative-ttl','0']


def realise(system, cache, caches, attempt=0):
    return ['nix-store','--realise',system,'--add-root',str(laptop.RUNTIME/'desktop')]+options(cache,caches,attempt)


def plan(system, cache, caches):
    """How many paths are still missing, and their download size."""
    text=subprocess.run(realise(system,cache,caches)+['--dry-run'],capture_output=True,text=True,timeout=600).stderr
    found=re.search(r'(?:these (\d+) paths|this path) will be fetched \(([\d.]+ [KMGT]iB) download',text)
    if not found: return (0,'',0)
    number,unit=found[2].split()
    return (int(found[1] or 1),found[2],int(float(number)*1024**('KMGT'.index(unit[0])+1)))


def received():
    total=0
    for card in Path('/sys/class/net').iterdir():
        if card.name == 'lo': continue
        try: total+=int((card/'statistics/rx_bytes').read_text())
        except (OSError,ValueError): continue
    return total


class Meter:
    """Downloaded data for the bar. A few packages are most of the download,
    so counting packages would race to the end and then appear stuck."""
    def __init__(self): self.total=0; self.shown=0; self.before=0; self.start=0

    def begin(self, remaining):
        self.total=max(self.total,remaining); self.before=self.total-remaining; self.start=received()

    def __call__(self):
        self.shown=max(self.shown,min(self.total,self.before+received()-self.start))
        return {'done':self.shown//2**20,'total':max(1,self.total//2**20),'unit':'MiB'}


def wait_online(log):
    if online(): return
    known=wifi.saved()
    if known:
        log.line('connecting to '+known[0]+' · you joined it before'); log.flush(force=True)
        deadline=time.monotonic()+wifi.GRACE
        while time.monotonic() < deadline:
            if online(): return
            time.sleep(1)
    log.line('warning: no internet yet · connect a cable or choose a Wi-Fi network')
    log.flush(force=True)
    while not online(): time.sleep(3)


def download(log, pending, caches):
    meter=Meter(); attempt=0
    while True:
        log.phase('online'); wait_online(log); log.line('ok: internet')
        if wifi.correct_clock(): log.line('ok: this computer had the wrong date; it is correct now')
        log.phase('download')
        try:
            count,size,remaining=plan(pending['system'],STATE/'cache',caches)
            if size:
                log.line(f'ok: {count} packages to go · {size}')
                meter.begin(remaining); log.meter=meter
            log.stream(realise(pending['system'],STATE/'cache',caches,attempt))
            return
        except (ValueError,subprocess.SubprocessError) as error:
            attempt+=1
            log.line('warning: '+str(error)+' · keeping finished packages and trying again')
            time.sleep(8)


def finish(pending):
    log=laptop.Journal('finish')
    keep=subprocess.Popen(['systemd-inhibit','--what=idle:sleep:handle-lid-switch','--who=XOS',
        '--why=Downloading your desktop','sleep','infinity'],stdin=subprocess.DEVNULL,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    try:
        download(log,pending,laptop.declaration()['caches'])
        log.phase('activate')
        log.stream(['nix-env','--profile','/nix/var/nix/profiles/system','--set',pending['system']])
        log.stream([pending['system']+'/bin/switch-to-configuration','boot'])
        log.phase('restart')
        shutil.rmtree(STATE/'cache',ignore_errors=True)
        (STATE/'finish.log').write_text(log.path.read_text())
        (STATE/'pending.json').unlink()
        log.line('ok: your desktop is ready'); log.snapshot('complete')
        print('XOS_DESKTOP_READY_V1',flush=True)
        subprocess.run(['sync'],check=True); time.sleep(6)
        subprocess.run(['systemctl','--no-block','reboot'],check=True)
    except Exception as error:
        log.line('error: '+str(error)); log.snapshot('failed',message=str(error)+'. Restarting continues where it stopped.')
        raise
    finally: keep.terminate(); keep.wait()


def respond(request, acknowledge):
    if isinstance(request,dict) and request.get('action') == 'wifi': wifi.request(request)
    elif request == {'action':'reboot'}: subprocess.run(['systemctl','--no-block','reboot'],check=True)
    else: raise ValueError('The desktop is already being installed')


def welcome():
    """The new desktop's island shows the finished installation once."""
    seen=STATE/'welcomed'; report=STATE/'finish.log'
    if seen.exists() or not report.is_file(): return
    rules=laptop.declaration()['rules']
    log=[{'tone':laptop.tone(text,rules),'text':text} for text in report.read_text().splitlines()[-80:]]
    laptop.publish(laptop.status('complete',[],3,'restart',log=log,plan='finish'))
    seen.touch()


def main():
    pending=laptop.locked(json.loads((STATE/'pending.json').read_text()))
    laptop.RUNTIME.mkdir(mode=0o755,exist_ok=True)
    wifi.watch(laptop.RUNTIME)
    threading.Thread(target=lambda: laptop.listen(respond),daemon=True).start()
    finish(pending)


if __name__ == '__main__':
    try: welcome() if sys.argv[1:] == ['welcome'] else main()
    except (OSError,ValueError,subprocess.SubprocessError) as error:
        print('XOS / First boot stopped: '+str(error),file=sys.stderr,flush=True)
        sys.exit(1)
