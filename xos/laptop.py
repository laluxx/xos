"""Live-only offline installer. The host has no writable execution entry point."""
from collections import deque
from functools import lru_cache
import hashlib
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import selectors
import shutil
import socket
import stat
import struct
import subprocess
import sys
import tempfile
import time

from . import wifi

RUNTIME=Path('/run/xos-installer')


@lru_cache(maxsize=1)
def declaration():
    from .installer import policy
    return policy()


def busy(row):
    return (any(row.get('mountpoints') or []) or row.get('type') in ('crypt','lvm','raid0','raid1','mpath')
            or any(busy(child) for child in row.get('children',[])))


def excluded(disk):
    """Why a disk cannot be erased, in words for the island; None when it is eligible."""
    data=declaration()
    if disk.get('type') != 'disk' or not re.fullmatch(r'/dev/[A-Za-z0-9_-]+',disk.get('path') or ''):
        return 'not a whole disk'
    if disk.get('tran') == 'usb': return 'USB drive'
    if disk.get('rm') is not False: return 'removable'
    if disk.get('ro') is not False: return 'read-only'
    if disk.get('tran') not in data['transports']:
        return 'unsupported connection ('+str(disk.get('tran') or 'unknown')+')'
    if type(disk.get('size')) is not int or disk['size'] < data['minimum_bytes']:
        return f"smaller than {data['minimum_bytes']//1024**3} GiB"
    if not isinstance(disk.get('mountpoints'),list) or busy(disk):
        return 'in use (mounted, LVM, RAID or unlocked encryption)'
    if not (disk.get('serial') or disk.get('wwn')) or not re.fullmatch(r'[0-9]+:[0-9]+',disk.get('maj:min') or ''):
        return 'no stable hardware identity'
    return None


def targets(disks):
    rows=[]
    for disk in disks:
        if excluded(disk): continue
        row={key:disk.get(key) for key in ('path','size','model','tran','serial','wwn','maj:min')}
        row['id']=hashlib.sha256(json.dumps(row,sort_keys=True).encode()).hexdigest()
        rows.append(row)
    return sorted(rows,key=lambda row:(row['tran'] != 'nvme',row['path']))


def select(identity, rows):
    matches=[row for row in rows if row['id'] == identity]
    if len(matches) != 1: raise ValueError('The selected disk changed or is unavailable; review it again')
    return matches[0]


def validate_request(request, rows):
    if (not isinstance(request,dict) or set(request) != {'action','target','erase','password'}
            or request['action'] != 'install' or request['erase'] is not True
            or not isinstance(request['password'],str) or not declaration()['account']['minimum_password'] <= len(request['password']) <= 256
            or any(c in request['password'] for c in '\n\r\0')):
        raise ValueError('Review the exact erase target and choose a password')
    return select(request['target'],rows)


def run(args, **kw):
    return subprocess.run(args,check=True,text=True,**kw)


def password_hash(password):
    result=run(['openssl','passwd','-6','-stdin'],input=password,capture_output=True).stdout.strip()
    if not result.startswith('$6$'): raise ValueError('Password hashing failed')
    return result


def status(state, targets, completed=0, phase='preflight', message='', log=(), measured=None, plan='phases'):
    data=declaration(); phases=data[plan]
    # Weights are declared; the copy share moves with counted store paths.
    share=min(1,measured['done']/measured['total']) if measured else 0
    weights=[row['weight'] for row in phases]+[0]
    percent=100 if state == 'complete' else min(99,int(sum(weights[:completed])+weights[completed]*share))
    storage=' · '.join(f"{row['mount']} {row['filesystem']} "+(f"{row['gib']} GiB" if row['gib'] else 'rest of disk')
                       for row in data['layout'])
    return {'schema':1,'state':state,'targets':targets,'completed':completed,'total':len(phases),'stage':plan,
            'phase':phase,'reboot':'offer' if plan == 'phases' else 'automatic','message':message,'storage':storage,'percent':percent,
            'username':data['account']['name'],'minimum_password':data['account']['minimum_password'],
            'phases':phases,'prompts':data['prompts'],
            'tones':{row['id']:row['color'] for row in data['tones']},
            'log':list(log),'measured':measured}


def publish_blocked(error):
    """The island must explain an unavailable installer, not just stay empty."""
    try: row=status('blocked',[],message=str(error),log=[{'tone':'danger','text':'error: '+str(error)}])
    except (OSError,ValueError,KeyError):
        row={'schema':1,'state':'blocked','targets':[],'completed':0,'total':1,'phase':'preflight',
             'reboot':'offer','message':str(error),'log':[]}
    publish(row)


def publish(row):
    RUNTIME.mkdir(mode=0o755,exist_ok=True)
    with tempfile.NamedTemporaryFile(mode='w',dir=RUNTIME,delete=False) as stream:
        path=Path(stream.name)
        try:
            json.dump(row,stream); stream.flush(); os.fsync(stream.fileno()); os.fchmod(stream.fileno(),0o644)
            os.replace(path,RUNTIME/'laptop.json')
        finally: path.unlink(missing_ok=True)


def readable(line):
    """Nix names a long address first; the reason is what helps."""
    found=re.match(r"warning: unable to download '[^']*': (.*?)(?:; retrying.*)?$",line)
    if not found: return line
    reason=re.sub(r'^SSL peer certificate or SSH remote key was not OK \(\d+\) ','',found[1])
    return 'warning: trying again · '+reason


def clean(line):
    """One terminal line as island text; None for listings that add nothing."""
    line=re.sub(r'\x1b\[[0-9;?]*[A-Za-z]','',line)
    line=''.join(char for char in line if char.isprintable()).rstrip()
    line=readable(line)
    copied=re.match(r"copying path '/nix/store/[a-z0-9]{32}-([^']+)'",line)
    if copied: return '+ '+copied[1]
    if not line or re.fullmatch(r'\s+/nix/store/\S+',line): return None
    return re.sub(r'/nix/store/[a-z0-9]{32}-','',line)[:240]


def tone(text, rules):
    for rule in rules:
        if text.startswith(rule['text']) if rule['kind'] == 'starts' else rule['text'] in text:
            return rule['tone']
    return 'muted'


class Journal:
    """The island's live log: real command output, toned by the Monad rules.

    Commands are shown, their standard input never is (it carries the password
    hash). Snapshots are throttled; the complete text stays in install.log.
    """
    def __init__(self, plan='phases'):
        self.plan=plan; self.meter=None
        self.entries=deque(maxlen=80); self.state='installing'; self.name=declaration()[plan][0]['id']
        self.completed=0; self.copied=0; self.total=0; self.published=0; self.pending=False
        RUNTIME.mkdir(mode=0o755,exist_ok=True)
        self.path=RUNTIME/'install.log'; self.path.write_text(''); self.path.chmod(0o644)

    def snapshot(self, state=None, message='', targets=()):
        self.state=state or self.state; self.pending=False; self.published=time.monotonic()
        measured={'done':min(self.copied,self.total),'total':self.total} if self.total else None
        if self.meter: measured=self.meter()
        publish(status(self.state,list(targets),self.completed,self.name,message,self.entries,measured,self.plan))

    def line(self, raw):
        text=clean(raw)
        if text is None: return
        if text.startswith('warning: ') and self.entries and self.entries[-1]['text'] == text: return
        if text.startswith('+ '): self.copied+=1
        self.entries.append({'tone':tone(text,declaration()['rules']),'text':text})
        with self.path.open('a') as stream: stream.write(text+'\n')
        print(text,flush=True)
        self.pending=True; self.flush()

    def flush(self, force=False):
        waited=time.monotonic()-self.published
        if self.pending and (force or waited > .15) or self.meter and waited > 1: self.snapshot()

    def phase(self, name):
        phases=declaration()[self.plan]
        self.completed=next(i for i,row in enumerate(phases) if row['id'] == name)
        self.name=name; self.copied=self.total=0; self.meter=None
        self.line('==> '+phases[self.completed]['title']); self.flush(force=True)

    def stream(self, args, input=None):
        self.line('$ '+' '.join(args))
        child=subprocess.Popen(args,stdin=subprocess.PIPE if input is not None else subprocess.DEVNULL,
                               stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
        if input is not None:
            child.stdin.write(input.encode()); child.stdin.close()
        tail=b''
        with selectors.DefaultSelector() as selector:
            selector.register(child.stdout,selectors.EVENT_READ)
            while True:
                if selector.select(.2):
                    data=os.read(child.stdout.fileno(),65536)
                    if not data: break
                    *lines,tail=re.split(rb'[\r\n]',tail+data)
                    for line in lines: self.line(line.decode(errors='replace'))
                    tail=tail[-4096:]
                self.flush()
        if tail: self.line(tail.decode(errors='replace'))
        child.stdout.close(); code=child.wait(); self.flush(force=True)
        if code: raise ValueError(f'{args[0]} exited {code}')


def partition_table(layout):
    rows=[(f"size={row['gib']}GiB, " if row['gib'] else '')+
          ('type=U' if row['filesystem'] == 'vfat' else 'type=L')+', name='+row['label'] for row in layout]
    return 'label: gpt\n'+'\n'.join(rows)+'\n'


def locked(configuration):
    """Both systems come from the image, never from a request."""
    for key in ('system','desktop'):
        if key in configuration and not re.fullmatch(r'/nix/store/[a-z0-9]{32}-nixos-system-xos-[A-Za-z0-9.+-]+',configuration[key]):
            raise ValueError('Invalid locked installed-system closure')
    if not configuration.get('system'): raise ValueError('Invalid locked installed-system closure')
    return configuration


def live_guard(root=Path('/')):
    marker=root/'etc/xos/live-installer.json'
    if not marker.is_file() or (marker.is_symlink() and not marker.resolve().is_relative_to(root/'nix/store')):
        raise ValueError('Installation is available only in the booted XOS live image')
    if os.geteuid() != 0: raise ValueError('The live installer requires its root service')
    from .installer import policy
    if not policy()['physical_execution']:
        raise ValueError('Physical installation has not passed its release gates')
    configuration=locked(json.loads(marker.read_text()))
    if not (root/'sys/firmware/efi').is_dir():
        raise ValueError('Boot this USB in UEFI mode to install XOS')
    if run(['findmnt','-n','-o','FSTYPE','/'],capture_output=True).stdout.strip() not in ('tmpfs','overlay'):
        raise ValueError('The root filesystem is not a live image')
    return configuration


def lsblk():
    fields='PATH,TYPE,SIZE,MODEL,TRAN,RM,RO,MOUNTPOINTS,MAJ:MIN,SERIAL,WWN'
    return json.loads(run(['lsblk','--json','--bytes','--output',fields],capture_output=True).stdout)['blockdevices']


def inventory():
    return targets(lsblk())


def review():
    """Inventory every disk, and say why the others are not offered."""
    disks=lsblk(); rules=declaration()['rules']
    lines=['==> '+declaration()['phases'][0]['title'],'ok: UEFI live system']
    for disk in disks:
        if disk.get('type') != 'disk' or re.match(r'/dev/(zram|ram|loop|fd)',disk.get('path') or ''): continue
        reason=excluded(disk)
        size=(disk.get('size') or 0)//1024**3
        name=f"{(disk.get('model') or 'disk').strip()} · {size} GiB · {disk.get('path')}"
        lines.append('skip: '+name+' · '+reason if reason else 'ok: '+name)
    found=targets(disks)
    publish(status('review',found,log=[{'tone':tone(line,rules),'text':line} for line in lines],
                   message='' if found else 'No disk can be erased safely. Nothing has been changed.'))
    return found


def check_target(row):
    current=select(row['id'],inventory())
    node=Path(current['path']); metadata=node.stat()
    if (not stat.S_ISBLK(metadata.st_mode)
            or f'{os.major(metadata.st_rdev)}:{os.minor(metadata.st_rdev)}' != current['maj:min']):
        raise ValueError('Selected block-device identity changed')
    names=run(['lsblk','-nr','-o','KNAME',str(node)],capture_output=True).stdout.split()
    if not names or any(list((Path('/sys/class/block')/name/'holders').iterdir()) for name in names):
        raise ValueError('The selected disk has active device holders')
    if subprocess.run(['mountpoint','-q','/mnt'],capture_output=True).returncode == 0:
        raise ValueError('/mnt is already in use')
    for label in (partition['label'] for partition in declaration()['layout']):
        existing=Path('/dev/disk/by-label')/label
        if existing.exists() and existing.resolve().name not in names:
            raise ValueError('Another attached XOS filesystem uses the installation labels')
    return node


def carry_connections(live, target):
    """Wi-Fi joined and Bluetooth devices paired in the live session keep working."""
    count=0
    for name in ('etc/NetworkManager/system-connections','var/lib/bluetooth'):
        for source in sorted((live/name).rglob('*')) if (live/name).is_dir() else ():
            if source.is_symlink() or not source.is_file(): continue
            destination=target/source.relative_to(live)
            destination.parent.mkdir(parents=True,exist_ok=True)
            parent=destination.parent
            while parent != target/name: parent.chmod(0o700); parent=parent.parent
            (target/name).chmod(0o700)
            destination.touch(mode=0o600); destination.chmod(0o600)
            destination.write_bytes(source.read_bytes()); count+=1
    return count


def boot_entry(log, node, label):
    """Prefer the new disk in firmware. The removable-media path still boots without this."""
    if not Path('/sys/firmware/efi/efivars').is_dir(): return
    try:
        listing=run(['efibootmgr'],capture_output=True).stdout
        for number in re.findall(r'^Boot([0-9A-F]{4})\*? '+re.escape(label)+r'(?:\t.*)?$',listing,re.M):
            log.stream(['efibootmgr','--quiet','--bootnum',number,'--delete-bootnum'])
        log.stream(['efibootmgr','--quiet','--create','--disk',str(node),'--part','1','--label',label,
                    '--loader',r'\EFI\systemd\systemd-bootx64.efi'])
        log.line('ok: firmware boot entry '+label)
    except (OSError,ValueError,subprocess.SubprocessError) as error:
        log.line('warning: firmware kept its boot order ('+str(error)+'); choose the internal disk if needed')


def check_drivers(name, carried, sys=Path('/sys')):
    """Refuse a disk the installed system could not find when it starts."""
    have={line.replace('-','_') for line in Path(carried).read_text().split()}
    needed=set(); place=(sys/'class/block'/name).resolve()
    while place != sys and sys in place.parents:
        module=place/'driver/module'
        # Without a state the driver is part of the kernel, which both systems share.
        if (module/'initstate').exists(): needed.add(module.resolve().name.replace('-','_'))
        place=place.parent
    missing=sorted(needed-have)
    if missing: raise ValueError('The installed system could not start from this disk: missing driver '+', '.join(missing)+'. Nothing was erased')
    return sorted(needed)


def copy_tree(source, target):
    """Copy with every core: reading the stick decompresses, which is processor work."""
    files=[]
    for folder,_,names in os.walk(source,followlinks=True):
        place=target/Path(folder).relative_to(source); place.mkdir()
        files+=[(Path(folder)/name,place/name) for name in names]
    with ThreadPoolExecutor(max(4,os.cpu_count() or 4)) as pool:
        for _ in pool.map(lambda pair: shutil.copy2(*pair),files): pass


def install(configuration,row,hashed):
    layout=declaration()['layout']; account=declaration()['account']['name']
    log=Journal()
    mounted=False; descriptor=None; inhibitor=None
    try:
        log.phase('preflight')
        live_guard()
        node=check_target(row)
        # Probe exclusive availability, then release that claim: blkid/wipefs must
        # acquire their own exclusive claim. Keep a read descriptor and reidentify
        # immediately before erasure; never hold a conflicting claim across tools.
        os.close(os.open(node,os.O_RDONLY|os.O_EXCL))
        descriptor=os.open(node,os.O_RDONLY)
        log.line(f"ok: {row.get('model') or 'disk'} is unchanged and unused")
        if configuration.get('drivers'):
            log.line('ok: starts with '+', '.join(check_drivers(node.name,configuration['drivers'])))
        # Closing the lid must not suspend a half-written disk.
        inhibitor=subprocess.Popen(['systemd-inhibit','--what=idle:sleep:handle-lid-switch','--who=XOS',
            '--why=Installing XOS','sleep','infinity'],stdin=subprocess.DEVNULL,
            stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        # Reidentify immediately before the first destructive operation.
        check_target(row)
        log.phase('partition')
        log.stream(['wipefs','--all',str(node)])
        log.stream(['sfdisk','--wipe','always','--wipe-partitions','always',str(node)],input=partition_table(layout))
        log.stream(['udevadm','settle','--timeout=30'])
        suffix='p' if node.name[-1].isdigit() else ''
        devices=[str(node)+suffix+str(index) for index in range(1,len(layout)+1)]
        for path in devices:
            if not stat.S_ISBLK(Path(path).stat().st_mode): raise ValueError('Expected partition did not appear')
        log.phase('filesystem')
        for path,partition in zip(devices,layout):
            log.stream(['mkfs.fat','-F','32','-n',partition['label'],path] if partition['filesystem'] == 'vfat'
                       else ['mkfs.ext4','-q','-F','-L',partition['label'],path])
        log.stream(['udevadm','settle','--timeout=30'])
        log.phase('mount')
        for path,partition in sorted(zip(devices,layout),key=lambda pair:pair[1]['mount']):
            place='/mnt'+partition['mount'].rstrip('/')
            Path(place).mkdir(exist_ok=True)
            options=['-o','umask=0077'] if partition['filesystem'] == 'vfat' else []
            log.stream(['mount','-t',partition['filesystem'],*options,path,place]); mounted=True
        log.phase('realize-system')
        log.total=len(run(['nix-store','--query','--requisites',configuration['system']],
                          capture_output=True).stdout.split())
        log.stream(['nixos-install','--root','/mnt','--system',configuration['system'],
             '--no-root-passwd','--no-channel-copy','--option','substituters','',
             # One package per core; Nix copies them one after another otherwise.
             '--option','max-substitution-jobs',str(max(4,os.cpu_count() or 4))])
        # No plaintext password is stored, logged or passed in process argv.
        log.stream(['chpasswd','--root','/mnt','--encrypted'],input=account+':'+hashed+'\n')
        log.line('ok: password set for '+account)
        if configuration.get('desktop'):
            # What no public cache has: this editor build, themes and settings.
            log.line('$ cp '+configuration['payload']+' /mnt/var/lib/xos/cache')
            state=Path('/mnt/var/lib/xos'); state.mkdir(parents=True,mode=0o700,exist_ok=True)
            copy_tree(Path(configuration['payload']),state/'cache')
            (state/'pending.json').write_text(json.dumps({'schema':1,'system':configuration['desktop']})+'\n')
        carried=carry_connections(Path('/'),Path('/mnt'))
        if carried: log.line(f'ok: kept {carried} Wi-Fi and Bluetooth records')
        boot_entry(log,node,'XOS')
        log.phase('write-generation-evidence')
        evidence=Path('/mnt/var/lib/xos'); evidence.mkdir(parents=True,mode=0o700,exist_ok=True)
        (evidence/'installation.json').write_text(json.dumps({'schema':1,'profile':configuration.get('profile'),
            'system':configuration['system'],'disk':row,'firmware':'uefi','completion':'offer-reboot'},indent=2)+'\n')
        (evidence/'install.log').write_text(log.path.read_text())
        log.phase('sync-and-unmount')
        log.stream(['sync']); log.stream(['umount','-R','/mnt']); mounted=False
        log.phase('ready-to-reboot'); log.completed+=1
        log.line('ok: XOS is installed'); log.snapshot('complete')
        print('XOS_LAPTOP_INSTALLED_V1',flush=True)
    except Exception as error:
        touched=log.completed > 0
        log.line('error: '+str(error))
        log.snapshot('failed',message=str(error)+('. The disk is partly written; trying again starts clean.'
                                                 if touched else '. Nothing was changed on the disk.'))
        raise
    finally:
        if inhibitor is not None: inhibitor.terminate(); inhibitor.wait()
        if descriptor is not None: os.close(descriptor)
        if mounted: subprocess.run(['umount','-R','/mnt'],capture_output=True)


def handle(request,configuration,acknowledge=lambda:None):
    current=json.loads((RUNTIME/'laptop.json').read_text())['state']
    if request == {'action':'refresh'}:
        if current == 'complete': return
        if current == 'installing': raise ValueError('An installation is running')
        review(); return
    if request == {'action':'reboot'}:
        if current != 'complete': raise ValueError('Installation has not completed')
        run(['systemctl','--no-block','reboot']); return
    if isinstance(request,dict) and request.get('action') == 'wifi':
        wifi.request(request); return
    if current != 'review': raise ValueError('Installation has already started or completed')
    row=validate_request(request,inventory())
    hashed=password_hash(request['password'])
    request.clear()
    # Progress comes from the status file. Copying can outlast any client timeout.
    acknowledge()
    install(configuration,row,hashed)


def server():
    configuration=live_guard()
    RUNTIME.mkdir(mode=0o755,exist_ok=True)
    review()
    wifi.watch(RUNTIME)
    listen(lambda request,acknowledge: handle(request,configuration,acknowledge))


def listen(respond):
    endpoint=RUNTIME/'control.sock'; endpoint.unlink(missing_ok=True)
    with socket.socket(socket.AF_UNIX) as listener:
        listener.bind(str(endpoint)); os.chown(endpoint,0,1000); os.chmod(endpoint,0o660); listener.listen(1)
        while True:
            with listener.accept()[0] as connection:
                connection.settimeout(10)
                _,uid,_=struct.unpack('3i',connection.getsockopt(socket.SOL_SOCKET,socket.SO_PEERCRED,12))
                if uid != 1000: continue
                answered=False
                def reply(row):
                    nonlocal answered
                    if not answered: connection.sendall(json.dumps(row).encode()+b'\n')
                    answered=True
                try:
                    payload=b''
                    while b'\n' not in payload:
                        chunk=connection.recv(1024)
                        if not chunk: break
                        payload+=chunk
                        if len(payload)>4096: raise ValueError('Request too large')
                    respond(json.loads(payload),lambda:reply({'ok':True}))
                    reply({'ok':True})
                except (ValueError,OSError,json.JSONDecodeError,subprocess.SubprocessError) as error:
                    # Credential-bearing request bytes never enter the journal.
                    print('XOS / installer request stopped: '+str(error),file=sys.stderr,flush=True)
                    message='The request was not understood' if isinstance(error,json.JSONDecodeError) else str(error)
                    try: reply({'ok':False,'message':message})
                    except OSError: pass


def client():
    payload=sys.stdin.buffer.readline(4097)
    if len(payload)>4096: raise ValueError('Request too large')
    with socket.socket(socket.AF_UNIX) as connection:
        connection.connect(str(RUNTIME/'control.sock')); connection.sendall(payload)
        connection.settimeout(120)
        reply=connection.recv(4096); sys.stdout.buffer.write(reply)
        return 0 if json.loads(reply).get('ok') else 1


if __name__ == '__main__':
    try:
        if sys.argv[1:] == ['serve']: server()
        elif sys.argv[1:] == ['client']: sys.exit(client())
        else: raise ValueError('Expected live service or island client')
    except (OSError,ValueError,subprocess.SubprocessError) as error:
        print('XOS / Live installer stopped: '+str(error),file=sys.stderr,flush=True)
        if sys.argv[1:] == ['serve']: publish_blocked(error)
        sys.exit(1)
