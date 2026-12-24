"""Retain qualified ISO bytes independently of build cache and workspace cleanup."""
import errno
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import time

from .backend import state_dir, selected_manifest
from .config import ROOT
from .readiness import release_record, verify_iso


def history_dir():
    return Path(os.environ.get('XDG_DATA_HOME',str(Path.home()/'.local/share')))/'xos/releases'


def digest(path):
    with path.open('rb') as stream:return hashlib.file_digest(stream,'sha256').hexdigest()


def installed_evidence(state,sha):
    for path in sorted((state/'laptop-test').glob('*/summary.json'),reverse=True):
        try:data=json.loads(path.read_text())
        except (OSError,ValueError):continue
        stages=data.get('stages',[])
        if (data.get('schema') == 1 and data.get('kind') == 'laptop-installation'
                and data.get('media_sha256') == sha and data.get('ok') is True
                and data.get('firmware') == 'uefi' and isinstance(stages,list)
                and len(stages)==3 and all(isinstance(s,dict) for s in stages)
                and [(s.get('phase'),s.get('exit_code')) for s in stages] == [('install',0),('finish',0),('verify',0)]):
            return data
    raise ValueError('No completed UEFI installation and independent disk boot for this exact ISO')


def archive(state,profile,directory=None):
    _,release,image=release_record(state,profile)
    sha=verify_iso(state,profile)[0]['sha256']
    for firmware in ('bios','uefi'):
        evidence=release.get('verification',{}).get(firmware,{})
        if (evidence.get('sha256')!=sha or evidence.get('exit_code')!=0
                or evidence.get('readiness') is not True):
            raise ValueError('Missing successful '+firmware.upper()+' live boot for this exact ISO')
    installation=installed_evidence(state,sha)
    directory=history_dir() if directory is None else Path(directory)
    directory.mkdir(parents=True,exist_ok=True,mode=0o700)
    target=directory/sha
    if target.exists() or target.is_symlink():
        if target.is_symlink() or not target.is_dir():raise ValueError('Invalid existing history directory')
        record=json.loads((target/'release.json').read_text())
        if record.get('sha256')!=sha or record.get('image')!=image.name or digest(target/image.name)!=sha:
            raise ValueError('Existing history checkpoint is corrupt; refusing to overwrite it')
        return target
    with tempfile.TemporaryDirectory(prefix='.candidate-',dir=directory) as tmp:
        staging=Path(tmp);retained=staging/image.name
        # A reflink is independent of later writes to the original, unlike a
        # hardlink. Other filesystems use a normal copy with the same checks.
        with image.open('rb') as source,retained.open('xb') as destination:
            try:fcntl.ioctl(destination.fileno(),0x40049409,source.fileno())
            except OSError as error:
                if error.errno not in (errno.EXDEV,errno.EOPNOTSUPP,errno.ENOTTY,errno.EINVAL):raise
                shutil.copyfileobj(source,destination,1024*1024)
            destination.flush();os.fsync(destination.fileno())
        if digest(retained)!=sha:raise ValueError('History copy checksum mismatch')
        retained.chmod(0o444)
        revision=subprocess.run(['git','rev-parse','HEAD'],cwd=ROOT,capture_output=True,text=True)
        dirty=subprocess.run(['git','status','--porcelain'],cwd=ROOT,capture_output=True,text=True)
        record={'schema':1,'kind':'iso-rollback-checkpoint','profile':profile,'image':image.name,
                'sha256':sha,'bytes':retained.stat().st_size,'qualification':'vm-tested',
                'physical_status':'unverified','saved_unix_ns':time.time_ns(),
                'revision':revision.stdout.strip() if revision.returncode==0 else None,
                'working_tree_dirty':bool(dirty.stdout) if dirty.returncode==0 else None,
                'release':release,'installation':installation}
        (staging/'release.json').write_text(json.dumps(record,indent=2)+'\n')
        (staging/'SHA256SUMS').write_text(f'{sha}  {image.name}\n')
        for path in (staging/'release.json',staging/'SHA256SUMS'):
            with path.open('rb') as stream:os.fsync(stream.fileno())
        os.rename(staging,target)
        descriptor=os.open(directory,os.O_RDONLY|os.O_DIRECTORY)
        try:os.fsync(descriptor)
        finally:os.close(descriptor)
    return target


def report(save=False,as_json=False):
    if save:
        target=archive(state_dir(),selected_manifest()['profile'])
        print('XOS / retained VM-tested image: '+str(target))
        return 0
    rows=[]
    for path in sorted(history_dir().glob('*/release.json')):
        if path.is_symlink() or path.parent.is_symlink():continue
        row=json.loads(path.read_text())
        rows.append({k:row.get(k) for k in ('profile','sha256','bytes','image','qualification','physical_status','revision')} | {'directory':str(path.parent)})
    data={'schema':1,'kind':'release-history','entries':rows,
          'scope':'retained image and recorded VM evidence; physical acceptance is separate; verify SHA256SUMS before reuse'}
    if as_json:print(json.dumps(data,indent=2))
    else:
        print('XOS / RELEASE HISTORY')
        for row in rows:print(f"  {row['profile']} {row['sha256'][:12]} · {row['qualification']} · {row['directory']}")
    return 0
