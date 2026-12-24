"""Wi-Fi for the installer screens, through NetworkManager."""
from email.utils import parsedate_to_datetime
import http.client
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import threading
import time
import uuid

CONNECTIONS=Path('/etc/NetworkManager/system-connections')
# A saved network gets this long to connect before anyone is asked anything.
GRACE=45
started=time.monotonic()
changed=threading.Event()


def online(host='cache.nixos.org'):
    """What matters is reaching the package cache, not having an address."""
    try:
        with socket.create_connection((host,443),timeout=4): return True
    except OSError: return False


def scan():
    text=subprocess.run(['nmcli','--terse','--escape','yes','--fields','SIGNAL,SECURITY,SSID','device','wifi','list'],
                        capture_output=True,text=True,timeout=25).stdout
    found={}
    for line in text.splitlines():
        parts=re.split(r'(?<!\\):',line,maxsplit=2)
        if len(parts) != 3: continue
        signal,security,name=parts
        name=re.sub(r'\\(.)',r'\1',name)
        # Company networks need certificates; they can be added on the desktop.
        if not name.strip() or not signal.isdigit() or '802.1X' in security: continue
        if name not in found or found[name]['signal'] < int(signal):
            found[name]={'ssid':name,'signal':int(signal),'security':security}
    return sorted(found.values(),key=lambda row:-row['signal'])[:12]


# 2026-12-01. No honest clock reads earlier than this release.
FLOOR=1796083200
clock_right=clock_moved=False
clock_lock=threading.Lock()


def network_time(host='cache.nixos.org'):
    """Plain HTTP on purpose: with a wrong clock no certificate is valid.

    It only makes certificates checkable again; packages stay signed.
    """
    connection=http.client.HTTPConnection(host,timeout=6)
    try:
        connection.request('HEAD','/nix-cache-info')
        return int(parsedate_to_datetime(connection.getresponse().getheader('Date')).timestamp())
    finally: connection.close()


def correct_clock(patience=12):
    """A laptop with an empty clock battery starts years ago. True if it was moved."""
    global clock_right, clock_moved
    with clock_lock: # The screen and the download both ask; once is enough.
        if not clock_right:
            # A missing or stuck clock tool must never stop an installation.
            try: clock_right,clock_moved=set_clock(patience)
            except (OSError,subprocess.SubprocessError) as error: print('XOS / clock left alone: '+str(error),flush=True)
        return clock_moved


def set_clock(patience):
    """Whether the clock is right, and whether it had to be moved."""
    def synchronized():
        return subprocess.run(['timedatectl','show','--property=NTPSynchronized','--value'],
                              capture_output=True,text=True,timeout=10).stdout.strip() == 'yes'
    deadline=time.monotonic()+patience; moved=False; exact=synchronized()
    while not exact and time.monotonic() < deadline: time.sleep(1); exact=synchronized()
    if not exact:
        try: now=network_time()
        except (OSError,TypeError,ValueError,http.client.HTTPException): return False,False
        if now < FLOOR: return False,False
        if abs(now-time.time()) > 60:
            moved=subprocess.run(['date','--utc','--set',f'@{now}'],capture_output=True,text=True,timeout=10).returncode == 0
            if not moved: return False,False
    # Keep it for the next start.
    subprocess.run(['hwclock','--systohc','--utc'],capture_output=True,text=True,timeout=20)
    return True,moved


def profiles():
    """Saved Wi-Fi networks: name and file."""
    found=[]
    for path in sorted(CONNECTIONS.glob('*.nmconnection')):
        value=re.search(r'^\[wifi\]$(?:\n(?!\[).*)*?\nssid=(.*)$',path.read_text(errors='replace'),re.M)
        if not value: continue
        name=value[1]
        if re.fullmatch(r'(\d{1,3};)+',name): name=bytes(int(part) for part in name.split(';')[:-1]).decode(errors='replace')
        found.append((name,path))
    return found


def saved(): return list(dict.fromkeys(name for name,_ in profiles()))


def current():
    """The Wi-Fi network in use, or nothing on a cable."""
    text=subprocess.run(['nmcli','--terse','--escape','yes','--fields','ACTIVE,SSID','device','wifi','list','--rescan','no'],
                        capture_output=True,text=True,timeout=25).stdout
    return next((re.sub(r'\\(.)',r'\1',line[4:]) for line in text.splitlines() if line.startswith('yes:')),'')


def view(connected, ssid, known, visible, waited):
    """What the screen shows. It only asks when no saved network can answer."""
    joining='' if connected or not known or waited > GRACE else known[0]
    return {'schema':1,'online':connected,'ssid':ssid if connected else '','joining':joining,
            'networks':[] if connected or joining else
            [{'ssid':n['ssid'],'signal':n['signal'],'secure':bool(n['security']),'saved':n['ssid'] in known} for n in visible]}


def rejoin(ssid, path):
    done=subprocess.run(['nmcli','--wait','40','connection','up','filename',str(path)],capture_output=True,text=True,timeout=60)
    if done.returncode: raise ValueError('Could not reach '+ssid+'. Enter its password if it has changed')


def join(ssid, secret):
    earlier=[path for name,path in profiles() if name == ssid]
    if earlier and not secret: rejoin(ssid,earlier[-1]); return
    network=next((row for row in scan() if row['ssid'] == ssid),None)
    if network is None: raise ValueError('That Wi-Fi network is no longer visible')
    lines=['[connection]','id='+re.sub(r'[^\w .-]','_',ssid),'uuid='+str(uuid.uuid4()),'type=wifi','',
           '[wifi]','mode=infrastructure','ssid='+''.join(f'{byte};' for byte in ssid.encode())]
    if network['security']:
        if not 8 <= len(secret) <= 63 or not secret.isprintable(): raise ValueError('A Wi-Fi password has 8 to 63 characters')
        only3='WPA3' in network['security'] and 'WPA2' not in network['security']
        lines+=['','[wifi-security]','key-mgmt='+('sae' if only3 else 'wpa-psk'),'psk='+secret.replace('\\','\\\\')]
    lines+=['','[ipv4]','method=auto','','[ipv6]','method=auto','']
    path=CONNECTIONS/('xos-'+str(uuid.uuid4())+'.nmconnection')
    with os.fdopen(os.open(path,os.O_WRONLY|os.O_CREAT|os.O_EXCL,0o600),'w') as stream: stream.write('\n'.join(lines))
    try:
        subprocess.run(['nmcli','connection','load',str(path)],capture_output=True,text=True,timeout=20)
        done=subprocess.run(['nmcli','--wait','40','connection','up','filename',str(path)],capture_output=True,text=True,timeout=60)
        if done.returncode: raise ValueError('Could not join '+ssid+'. Check the password and try again')
    except (ValueError,subprocess.SubprocessError):
        path.unlink(missing_ok=True)
        subprocess.run(['nmcli','connection','reload'],capture_output=True,text=True,timeout=20)
        raise
    # One profile per network: the password that worked.
    for old in earlier: old.unlink(missing_ok=True)
    if earlier: subprocess.run(['nmcli','connection','reload'],capture_output=True,text=True,timeout=20)


def request(row):
    if set(row) != {'action','ssid','password'} or not all(isinstance(value,str) for value in row.values()):
        raise ValueError('Choose a Wi-Fi network')
    global started
    join(row['ssid'],row['password'])
    # Joined; internet follows in a moment. Do not ask again meanwhile.
    started=time.monotonic(); changed.set()


def watch(directory):
    """Keep network.json current for the screen, apart from installation progress."""
    def loop():
        global started
        previous=None
        while True:
            changed.clear(); pause=4
            try:
                known=saved(); waited=time.monotonic()-started
                if previous is None and known: connected=False # Say so before the first slow check.
                else: connected=online()
                if connected: started=time.monotonic()
                if connected: correct_clock()
                waiting=not connected and known and waited <= GRACE
                row=view(connected,current() if connected else '',known,[] if connected or waiting else scan(),waited)
                if waiting: pause=1
                if row != previous:
                    temporary=Path(directory)/'network.tmp'
                    temporary.write_text(json.dumps(row)); temporary.chmod(0o644)
                    os.replace(temporary,Path(directory)/'network.json'); previous=row
            except (OSError,subprocess.SubprocessError) as error:
                print('XOS / network status: '+str(error),file=sys.stderr,flush=True)
            changed.wait(pause)
    threading.Thread(target=loop,daemon=True).start()
