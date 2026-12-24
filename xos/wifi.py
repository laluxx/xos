"""Wi-Fi for the installer screens, through NetworkManager."""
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


def join(ssid, secret):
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


def request(row):
    if set(row) != {'action','ssid','password'} or not all(isinstance(value,str) for value in row.values()):
        raise ValueError('Choose a Wi-Fi network')
    join(row['ssid'],row['password'])


def watch(directory):
    """Keep network.json current for the screen, apart from installation progress."""
    def loop():
        previous=None
        while True:
            try:
                connected=online()
                row={'schema':1,'online':connected,'networks':[] if connected else
                     [{'ssid':n['ssid'],'signal':n['signal'],'secure':bool(n['security'])} for n in scan()]}
                if row != previous:
                    temporary=Path(directory)/'network.tmp'
                    temporary.write_text(json.dumps(row)); temporary.chmod(0o644)
                    os.replace(temporary,Path(directory)/'network.json'); previous=row
            except (OSError,subprocess.SubprocessError) as error:
                print('XOS / network status: '+str(error),file=sys.stderr,flush=True)
            time.sleep(4)
    threading.Thread(target=loop,daemon=True).start()
