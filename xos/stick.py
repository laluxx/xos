"""Write the qualified image to one exact USB stick and read every byte back."""
from pathlib import Path
import re
import subprocess

from .config import ROOT
from .release_history import archive


def connected():
    return sorted(path.name for path in Path('/dev/disk/by-id').glob('usb-*-0:0'))


def command(image, sha, identity):
    if not re.fullmatch(r'usb-[A-Za-z0-9._:-]+-0:0',identity):
        raise ValueError('Name the whole stick by identity. Connected: '+(', '.join(connected()) or 'none'))
    # The text itself is passed, so a later edit cannot change what runs as root.
    return ['pkexec','bash','-c',(ROOT/'nix/write-stick.sh').read_text(),'write-stick',str(image),sha,identity]


MIB=1048576
SECTIONS=(('early start',1,3),('installer',4,4),('installed system',8,4))


def sections(raw):
    """The parts nix/recorder.sh wrote behind the image."""
    if not raw.startswith(b'XOS_STICK_LOG_V1'): raise ValueError('This stick has no room for a log. Write it again with make stick')
    return {name:raw[start*MIB:(start+size)*MIB].split(b'\0',1)[0].decode(errors='replace') for name,start,size in SECTIONS}


def read_log(identity):
    """Bring back what the stick recorded on a real machine. Reads only."""
    from .backend import state_dir
    if identity == 'last': identity=(state_dir()/'stick').read_text().strip()
    command(Path('image'),'',identity)
    raw=subprocess.run(['pkexec','dd','if=/dev/disk/by-id/'+identity,'bs=1M','skip=4096','count=12','status=none'],check=True,capture_output=True).stdout
    target=state_dir()/'logs'/'stick'; target.mkdir(parents=True,exist_ok=True)
    for name,text in sections(raw).items():
        path=target/(name.replace(' ','-')+'.log'); path.write_text(text)
        print(f'XOS / {name}: {len(text.splitlines())} lines / {path}')
    return 0


def write(identity):
    from .backend import selected_manifest, state_dir
    remembered=state_dir()/'stick'
    if identity == 'last': identity=remembered.read_text().strip() if remembered.is_file() else ''
    command(Path('image'),'',identity)
    # Retained and checked: passed firmware boots plus install, download and desktop.
    kept=archive(state_dir(),selected_manifest()['profile'])
    image=next(kept.glob('*.iso'))
    print(f'XOS / {image} -> {identity}\nEverything on that stick will be erased.',flush=True)
    code=subprocess.run(command(image,kept.name,identity)).returncode
    if code: print('\n❌ NOT READY · the stick was not verified. Do not boot it.',flush=True)
    else:
        remembered.write_text(identity+'\n')
        print(f'\n✅ READY · {kept.name[:12]} · every byte checked and ejected. Unplug it and boot it.',flush=True)
    return code
