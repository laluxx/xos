"""Live-only offline installer. The host has no writable execution entry point."""
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import stat
import struct
import subprocess
import sys
import tempfile

RUNTIME=Path('/run/xos-installer')
TOKEN=Path('/sys/firmware/qemu_fw_cfg/by_name/opt/xos/laptop-test/raw')


def targets(disks, lab=False):
    from .installer import policy
    declaration=policy()
    def busy(row):
        return (any(row.get('mountpoints') or []) or row.get('type') in ('crypt','lvm','raid0','raid1','mpath')
                or any(busy(child) for child in row.get('children',[])))
    rows=[]
    for disk in disks:
        laboratory=lab and disk.get('serial') == 'xos-laptop-test' and disk.get('path') == '/dev/vda'
        if (disk.get('type') != 'disk' or disk.get('rm') is not False or disk.get('ro') is not False
                or (disk.get('tran') not in declaration['transports'] and not laboratory)
                or type(disk.get('size')) is not int or disk['size'] < declaration['minimum_bytes'] or busy(disk)
                or not isinstance(disk.get('mountpoints'),list)
                or not (disk.get('serial') or disk.get('wwn'))
                or not re.fullmatch(r'/dev/[A-Za-z0-9_-]+',disk.get('path',''))
                or not re.fullmatch(r'[0-9]+:[0-9]+',disk.get('maj:min',''))):
            continue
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
            or not isinstance(request['password'],str) or not 8 <= len(request['password']) <= 256
            or any(c in request['password'] for c in '\n\r\0')):
        raise ValueError('Review the exact erase target and choose a password of at least eight characters')
    return select(request['target'],rows)


def run(args, **kw):
    return subprocess.run(args,check=True,text=True,**kw)


def password_hash(password):
    result=run(['openssl','passwd','-6','-stdin'],input=password,capture_output=True).stdout.strip()
    if not result.startswith('$6$'): raise ValueError('Password hashing failed')
    return result


def status(state, targets, completed=0, phase='preflight', message=''):
    return {'schema':1,'state':state,'targets':targets,'completed':completed,'total':8,
            'phase':phase,'reboot':'offer','message':message,'storage':'UEFI · ext4 · no encryption',
            'username':'l'}


def publish(row):
    RUNTIME.mkdir(mode=0o755,exist_ok=True)
    with tempfile.NamedTemporaryFile(mode='w',dir=RUNTIME,delete=False) as stream:
        path=Path(stream.name)
        try:
            json.dump(row,stream); stream.flush(); os.fsync(stream.fileno()); os.fchmod(stream.fileno(),0o644)
            os.replace(path,RUNTIME/'laptop.json')
        finally: path.unlink(missing_ok=True)


def lab_mode():
    return TOKEN.is_file() and TOKEN.read_bytes().strip(b'\0\n') == b'install' and subprocess.run(
        ['systemd-detect-virt','--vm','--quiet'],capture_output=True).returncode == 0


def live_guard(root=Path('/')):
    marker=root/'etc/xos/live-installer.json'
    if not marker.is_file() or (marker.is_symlink() and not marker.resolve().is_relative_to(root/'nix/store')):
        raise ValueError('Installation is available only in the booted XOS live image')
    if os.geteuid() != 0: raise ValueError('The live installer requires its root service')
    from .installer import policy
    if not policy()['physical_execution'] and not lab_mode():
        raise ValueError('Physical installation has not passed its release gates')
    configuration=json.loads(marker.read_text())
    if not re.fullmatch(r'/nix/store/[a-z0-9]{32}-nixos-system-xos-[A-Za-z0-9.+-]+',configuration.get('system','')):
        raise ValueError('Invalid locked installed-system closure')
    if not (root/'sys/firmware/efi').is_dir():
        raise ValueError('Boot this USB in UEFI mode to install XOS')
    if run(['findmnt','-n','-o','FSTYPE','/'],capture_output=True).stdout.strip() not in ('tmpfs','overlay'):
        raise ValueError('The root filesystem is not a live image')
    return configuration


def inventory():
    fields='PATH,TYPE,SIZE,MODEL,TRAN,RM,RO,MOUNTPOINTS,MAJ:MIN,SERIAL,WWN'
    data=json.loads(run(['lsblk','--json','--bytes','--output',fields],capture_output=True).stdout)
    return targets(data['blockdevices'],lab=lab_mode())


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
    for label in ('XOS_ROOT','XOS_EFI'):
        existing=Path('/dev/disk/by-label')/label
        if existing.exists() and existing.resolve().name not in names:
            raise ValueError('Another attached XOS filesystem uses the installation labels')
    return node


def install(configuration,row,hashed):
    live_guard()
    node=check_target(row)
    # Probe exclusive availability, then release that claim: blkid/wipefs must
    # acquire their own exclusive claim. Keep a read descriptor and reidentify
    # immediately before erasure; never hold a conflicting claim across tools.
    probe=os.open(node,os.O_RDONLY|os.O_EXCL)
    os.close(probe)
    descriptor=os.open(node,os.O_RDONLY)
    mounted=False
    step='preflight'; count=0
    def progress(phase,completed):
        nonlocal step,count
        step=phase; count=completed
        publish(status('installing',[],completed,phase))
    try:
        # Reidentify immediately before the first destructive operation.
        check_target(row)
        progress('partition',1)
        run(['wipefs','--all',str(node)])
        run(['sfdisk','--wipe','always',str(node)],input='label: gpt\nsize=1GiB, type=U, name=XOS_EFI\ntype=L, name=XOS_ROOT\n')
        run(['udevadm','settle','--timeout=30'])
        suffix='p' if node.name[-1].isdigit() else ''
        esp=str(node)+suffix+'1'; root=str(node)+suffix+'2'
        for path in (esp,root):
            if not stat.S_ISBLK(Path(path).stat().st_mode): raise ValueError('Expected partition did not appear')
        progress('filesystem',2)
        run(['mkfs.fat','-F','32','-n','XOS_EFI',esp])
        run(['mkfs.ext4','-F','-L','XOS_ROOT',root])
        run(['udevadm','settle','--timeout=30'])
        progress('mount',3)
        Path('/mnt').mkdir(exist_ok=True)
        run(['mount','-t','ext4',root,'/mnt']); mounted=True
        Path('/mnt/boot').mkdir(exist_ok=True)
        run(['mount','-t','vfat','-o','umask=0077',esp,'/mnt/boot'])
        progress('realize-system',4)
        run(['nixos-install','--root','/mnt','--system',configuration['system'],
             '--no-root-passwd','--no-channel-copy','--option','substituters',''])
        # No plaintext password is stored, logged or passed in process argv.
        run(['chpasswd','--root','/mnt','--encrypted'],input='l:'+hashed+'\n',capture_output=True)
        progress('write-generation-evidence',5)
        evidence=Path('/mnt/var/lib/xos'); evidence.mkdir(parents=True,mode=0o700,exist_ok=True)
        (evidence/'installation.json').write_text(json.dumps({'schema':1,'profile':'personal',
            'system':configuration['system'],'disk':row,'firmware':'uefi','completion':'offer-reboot'},indent=2)+'\n')
        progress('sync-and-unmount',6)
        run(['sync']); run(['umount','-R','/mnt']); mounted=False
        publish(status('complete',[],8,'ready-to-reboot'))
        print('XOS_LAPTOP_INSTALLED_V1',flush=True)
        if lab_mode(): Path('/dev/ttyS0').write_text('XOS_LAPTOP_INSTALLED_V1\n')
    except Exception:
        publish(status('failed',[],count,step,'Installation stopped. Open the installer journal for details; the disk may be partially written.'))
        raise
    finally:
        os.close(descriptor)
        if mounted: subprocess.run(['umount','-R','/mnt'],capture_output=True)


def handle(request,configuration):
    current=json.loads((RUNTIME/'laptop.json').read_text())['state']
    if request == {'action':'refresh'}:
        if current == 'complete': return
        publish(status('review',inventory())); return
    if request == {'action':'reboot'}:
        if json.loads((RUNTIME/'laptop.json').read_text())['state'] != 'complete':
            raise ValueError('Installation has not completed')
        run(['systemctl','--no-block','reboot']); return
    if current != 'review': raise ValueError('Installation has already started or completed')
    row=validate_request(request,inventory())
    hashed=password_hash(request['password'])
    request.clear()
    install(configuration,row,hashed)


def server():
    configuration=live_guard()
    RUNTIME.mkdir(mode=0o755,exist_ok=True)
    publish(status('review',inventory()))
    # A deliberately separate disposable-QEMU driver exercises this same engine.
    if lab_mode():
        rows=inventory()
        if len(rows) != 1 or rows[0]['serial'] != 'xos-laptop-test':
            raise ValueError('Disposable laptop test requires its one exact disk')
        handle({'action':'install','target':rows[0]['id'],'erase':True,
                'password':'XOS disposable test password'},configuration)
    endpoint=RUNTIME/'control.sock'; endpoint.unlink(missing_ok=True)
    with socket.socket(socket.AF_UNIX) as listener:
        listener.bind(str(endpoint)); os.chown(endpoint,0,1000); os.chmod(endpoint,0o660); listener.listen(1)
        while True:
            with listener.accept()[0] as connection:
                connection.settimeout(10)
                _,uid,_=struct.unpack('3i',connection.getsockopt(socket.SOL_SOCKET,socket.SO_PEERCRED,12))
                if uid != 1000: continue
                try:
                    payload=b''
                    while b'\n' not in payload:
                        chunk=connection.recv(1024)
                        if not chunk: break
                        payload+=chunk
                        if len(payload)>4096: raise ValueError('Request too large')
                    handle(json.loads(payload),configuration)
                    connection.sendall(b'{"ok":true}\n')
                except (ValueError,OSError,json.JSONDecodeError,subprocess.SubprocessError) as error:
                    # Credential-bearing request bytes never enter the journal.
                    print('XOS / installer request stopped: '+str(error),file=sys.stderr,flush=True)
                    try: connection.sendall(b'{"ok":false}\n')
                    except OSError: pass


def client():
    payload=sys.stdin.buffer.readline(4097)
    if len(payload)>4096: raise ValueError('Request too large')
    with socket.socket(socket.AF_UNIX) as connection:
        connection.connect(str(RUNTIME/'control.sock')); connection.sendall(payload)
        connection.settimeout(1800)
        reply=connection.recv(1024); sys.stdout.buffer.write(reply)
        return 0 if json.loads(reply).get('ok') else 1


if __name__ == '__main__':
    try:
        if sys.argv[1:] == ['serve']: server()
        elif sys.argv[1:] == ['client']: sys.exit(client())
        else: raise ValueError('Expected live service or island client')
    except (OSError,ValueError,subprocess.SubprocessError) as error:
        print('XOS / Live installer stopped: '+str(error),file=sys.stderr,flush=True)
        if lab_mode(): Path('/dev/ttyS0').write_text('XOS_LAPTOP_FAILED_V1\n')
        sys.exit(1)
