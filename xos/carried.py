"""Record which desktop paths cache.nixos.org serves; the stick carries the rest.

Decided from the cache's own signatures in the builder's store, so no store
path of this machine is sent anywhere. A stale record only enlarges the image.
"""
import json
import os
import subprocess

from .config import ROOT

SIGNER='cache.nixos.org-1:'


def served(info):
    rows=info.get('info',info)
    return sorted(path.split('/')[-1] for path,row in rows.items()
                  if any(name.startswith(SIGNER) for name in (row or {}).get('signatures') or []))


def configure():
    from .backend import nix_command
    from .parallel import nix_parallel_args
    nix=nix_command()
    path=subprocess.run(nix+['build','--no-update-lock-file','--no-link','--print-out-paths']+nix_parallel_args()
                        +[f'path:{ROOT}#desktop-target'],check=True,stdout=subprocess.PIPE,text=True).stdout.strip()
    info=json.loads(subprocess.run(nix+['path-info','--recursive','--json',path],check=True,stdout=subprocess.PIPE,text=True).stdout)
    names=served(info)
    if not names: raise ValueError('No signed paths found; the carried-package record was left unchanged')
    temporary=ROOT/f'cache.lock.json.{os.getpid()}.tmp'
    try:
        temporary.write_text(json.dumps({'schema':1,'paths':names},indent=1)+'\n')
        os.replace(temporary,ROOT/'cache.lock.json')
    finally: temporary.unlink(missing_ok=True)
    print(f'XOS / {len(names)} desktop packages come from cache.nixos.org')
    return 0
