#!/usr/bin/env python3
"""Explicit, no-clobber filesystem operations for the island.

Each item is an independent transaction. A failed batch reports exactly which
items committed; no rollback of successfully moved or trashed user data.
Linux renameat2 is required for atomic no-replace publication. Cross-device
moves are deliberately refused rather than silently becoming copy/delete.
"""
import ctypes
import errno
import json
import os
import re
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import tempfile

MAX_ITEMS = 64
MAX_REQUEST_BYTES = 96 * 1024


def leaf(name):
    """Validate a single filename, never a path or a traversal component."""
    if not isinstance(name, str) or not name or name in ('.', '..') or '/' in name or '\0' in name:
        raise ValueError('Enter a single valid filename')
    if len(os.fsencode(name)) > 255:
        raise ValueError('Filename is too long')
    return name


def rename_new(source, target):
    """Publish without replacing any existing entry, including dangling links."""
    libc = ctypes.CDLL(None, use_errno=True)
    fn = getattr(libc, 'renameat2', None)
    if fn is None:
        raise OSError(errno.ENOSYS, 'Atomic no-replace rename unavailable')
    fn.argtypes = (ctypes.c_int, ctypes.c_char_p, ctypes.c_int, ctypes.c_char_p, ctypes.c_uint)
    fn.restype = ctypes.c_int
    if fn(-100, os.fsencode(source), -100, os.fsencode(target), 1):
        code = ctypes.get_errno()
        raise OSError(code, os.strerror(code), str(target))


def existing(path):
    """Resolve the parent only; a selected symlink is an object, not its target."""
    if not isinstance(path, str) or not os.path.isabs(path) or len(path) > 4096:
        raise ValueError('Invalid source path')
    p = Path(path)
    p = p.parent.resolve(strict=True) / leaf(p.name)
    mode = p.lstat().st_mode
    if not (stat.S_ISDIR(mode) or stat.S_ISREG(mode) or stat.S_ISLNK(mode)):
        raise ValueError('Unsupported file type')
    return p


def copy_tree(source, target):
    """Copy regular files/directories/links; never read a FIFO or follow a link."""
    mode = source.lstat().st_mode
    if stat.S_ISLNK(mode):
        target.symlink_to(os.readlink(source))
    elif stat.S_ISREG(mode):
        # O_NOFOLLOW and O_NONBLOCK avoid following a replaced link or hanging
        # on a replaced FIFO. This is not a sandbox against concurrent writers.
        fd = os.open(source, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
        with os.fdopen(fd, 'rb') as src:
            if not stat.S_ISREG(os.fstat(src.fileno()).st_mode):
                raise ValueError('Source changed to an unsupported file type')
            with target.open('xb') as dst:
                shutil.copyfileobj(src, dst, 1024 * 1024)
            os.chmod(target, stat.S_IMODE(os.fstat(src.fileno()).st_mode) & 0o777)
    elif stat.S_ISDIR(mode):
        target.mkdir()
        for child in source.iterdir():
            copy_tree(child, target / child.name)
        os.chmod(target, stat.S_IMODE(mode) & 0o777)
    else:
        raise ValueError('Unsupported file type inside directory')


def copy_new(source, target):
    """Stage in the destination filesystem; expose only a completed copy."""
    if os.path.lexists(target):
        raise FileExistsError(errno.EEXIST, 'Destination already exists', str(target))
    with tempfile.TemporaryDirectory(prefix='.quickshell-copy-', dir=target.parent) as tmp:
        staging = Path(tmp) / 'entry'
        copy_tree(source, staging)
        rename_new(staging, target)


def identity(info):
    return [str(n) for n in (info.st_dev, info.st_ino, info.st_size, info.st_mtime_ns, info.st_ctime_ns)]


def valid_identity(value):
    return isinstance(value, list) and len(value) == 5 and all(isinstance(v, str) and re.fullmatch(r"-?[0-9]{1,24}", v) for v in value)


def perform(request):
    if not isinstance(request, dict):
        raise ValueError('Invalid request')
    action = request.get('action')
    if action not in ('mkdir', 'touch', 'rename', 'copy', 'move', 'trash'):
        raise ValueError('Unknown file operation')
    folder = Path(request['directory']).resolve(strict=True)
    if not folder.is_dir():
        raise ValueError('Destination is not a directory')
    paths = request.get('paths', [])
    if not isinstance(paths, list) or len(paths) > MAX_ITEMS or any(not isinstance(p, str) for p in paths):
        raise ValueError('Invalid or oversized selection')
    paths = list(dict.fromkeys(paths))
    if action in ('mkdir', 'touch'):
        if paths:
            raise ValueError('Creation takes no source files')
        target = folder / leaf(request.get('name'))
        if action == 'mkdir':
            target.mkdir()
        else:
            with target.open('xb'):
                pass
        return {'ok': True, 'done': [str(target)], 'errors': []}
    if not paths or (action == 'rename' and len(paths) != 1):
        raise ValueError('Select the required source files')
    if action == 'rename':
        leaf(request.get('name'))
    identities = request.get('identities')
    if not isinstance(identities, dict) or set(identities) != set(paths) or not all(valid_identity(v) for v in identities.values()):
        raise ValueError('Missing or invalid source snapshot; refresh and select again')
    done, errors = [], []
    for raw in paths:
        try:
            source = existing(raw)
            if identity(source.lstat()) != identities[raw]:
                raise ValueError('Source changed; refresh and select again')
            if action in ('rename', 'trash') and source.parent != folder:
                raise ValueError('Source is outside the displayed directory')
            target = folder / (request['name'] if action == 'rename' else source.name)
            if action == 'trash':
                # GIO implements the desktop trash protocol; no unlink fallback.
                subprocess.run(['gio', 'trash', '--', str(source)], check=True,
                               stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, timeout=30)
            else:
                if source == target or (source.is_dir() and not source.is_symlink() and source in target.parents):
                    raise ValueError('Cannot transfer an entry into itself')
                if action == 'copy':
                    copy_new(source, target)
                else:
                    rename_new(source, target)
            done.append(raw)
        except (OSError, ValueError, RuntimeError, subprocess.SubprocessError) as exc:
            errors.append({'path': raw, 'message': str(exc)[:500]})
    return {'ok': not errors, 'done': done, 'errors': errors}


def main():
    try:
        raw = sys.argv[1]
        if len(os.fsencode(raw)) > MAX_REQUEST_BYTES:
            raise ValueError('Request exceeds size limit')
        response = perform(json.loads(raw))
    except (OSError, ValueError, RuntimeError, KeyError, IndexError, TypeError) as exc:
        response = {'ok': False, 'done': [], 'errors': [{'path': '', 'message': str(exc)[:500]}]}
    print(json.dumps(response, ensure_ascii=True))


if __name__ == '__main__':
    main()
