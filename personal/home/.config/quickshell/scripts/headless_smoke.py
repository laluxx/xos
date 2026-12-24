#!/usr/bin/env python3
"""Start the actual shell in a disposable, isolated headless Wayland session.

Requires bubblewrap, Sway, D-Bus and Qt 6 Quickshell. No host home, runtime
sockets, compositor, system bus, network, GPU or writable config are exposed.
Set SWAY_ROOT to an extracted Sway package when it is unavailable system-wide.
This checks native QML loading and IPC/panel behavior, not Hyprland focus.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import stat
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]


def require_programs(names):
    found = {name: shutil.which(name) for name in names}
    sway_root = os.environ.get('SWAY_ROOT')
    if sway_root:
        candidate = Path(sway_root).expanduser() / 'usr/bin/sway'
        found['sway'] = str(candidate) if candidate.is_file() else None
    qs = shutil.which('qs') or shutil.which('quickshell')
    missing = [name for name, path in found.items() if not path]
    if not qs:
        missing.append('qs/quickshell (Qt 6)')
    if missing:
        raise RuntimeError('missing native prerequisites: ' + ', '.join(missing))
    return found, qs


def sandbox():
    found, qs = require_programs(('bwrap', 'sway', 'dbus-run-session', 'python3'))
    # Do not silently fall back to running the shell in the user's session.
    mounted = ['/usr', '/etc', '/bin', '/sbin', '/lib', '/lib64', '/opt']
    sway_root = None
    if os.environ.get('SWAY_ROOT'):
        requested = Path(os.environ['SWAY_ROOT']).expanduser()
        if requested.is_symlink():
            raise RuntimeError('SWAY_ROOT must not be a symlink')
        sway_root = requested.resolve()
        if not sway_root.is_dir():
            raise RuntimeError(f'SWAY_ROOT is not a directory: {sway_root}')
    for name, tool in found.items():
        if (name == 'sway' and sway_root
                and Path(tool).resolve().is_relative_to(sway_root)):
            continue
        if not any(Path(tool).resolve().is_relative_to(Path(p)) for p in mounted):
            raise RuntimeError(f'{tool} is outside isolated system paths; install the native runtime system-wide')
    if not any(Path(qs).resolve().is_relative_to(Path(p)) for p in mounted):
        raise RuntimeError(f'{qs} is outside isolated system paths; install the native runtime system-wide')
    args = [found['bwrap'], '--unshare-all', '--die-with-parent', '--new-session', '--clearenv']
    for path in mounted:
        if Path(path).exists():
            if Path(path).is_symlink():
                args += ['--symlink', os.readlink(path), path]
            else:
                args += ['--ro-bind', path, path]
    sway_executable = found['sway']
    native_path = '/usr/local/bin:/usr/bin:/bin'
    native_libraries = ''
    if sway_root:
        args += ['--dir', '/native-sway']
        args += ['--ro-bind', str(sway_root), '/native-sway']
        sway_executable = '/native-sway/usr/bin/sway'
        native_path = '/native-sway/usr/bin:' + native_path
        native_libraries = '/native-sway/usr/lib'
    args += ['--dev', '/dev', '--proc', '/proc', '--tmpfs', '/tmp', '--tmpfs', '/run',
             '--ro-bind', str(ROOT), '/config', '--chdir', '/config',
             '--setenv', 'PATH', native_path,
             '--setenv', 'LD_LIBRARY_PATH', native_libraries,
             '--setenv', 'HOME', '/tmp/home', '--setenv', 'XDG_RUNTIME_DIR', '/tmp/runtime',
             '--setenv', 'XDG_CONFIG_HOME', '/tmp/home/config', '--setenv', 'XDG_CACHE_HOME', '/tmp/home/cache',
             '--setenv', 'XDG_DATA_HOME', '/tmp/home/data', '--setenv', 'XDG_STATE_HOME', '/tmp/home/state',
             '--setenv', 'XDG_SESSION_TYPE', 'wayland', '--setenv', 'LANG', 'C.UTF-8',
             '--setenv', 'QT_QPA_PLATFORM', 'wayland', '--setenv', 'QT_QUICK_BACKEND', 'software',
             '--setenv', 'LIBGL_ALWAYS_SOFTWARE', '1',
             found['dbus-run-session'], '--', found['python3'], '/config/scripts/headless_smoke.py', '--inside', '--qs', qs, '--sway', sway_executable]
    return subprocess.run(args, timeout=100, check=False).returncode


def wait_for(callback, process, timeout, description):
    deadline = time.monotonic() + timeout
    last = None
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise RuntimeError(f'{description}: process exited {process.returncode}')
        try:
            last = callback()
            if last:
                return last
        except (OSError, ValueError, subprocess.TimeoutExpired) as exc:
            last = str(exc)
        time.sleep(.15)
    raise RuntimeError(f'{description}: timed out ({last})')


def inside(qs, sway):
    # Refuse direct --inside invocation in a normal desktop environment.
    if not qs or not sway or os.environ.get('HOME') != '/tmp/home' or os.environ.get('XDG_RUNTIME_DIR') != '/tmp/runtime' or os.environ.get('WAYLAND_DISPLAY') or os.environ.get('HYPRLAND_INSTANCE_SIGNATURE') or ROOT != Path('/config'):
        raise RuntimeError('inside mode requires the isolated sandbox')
    runtime = Path('/tmp/runtime')
    runtime.mkdir(mode=0o700)
    Path('/tmp/home').mkdir(mode=0o700)
    config = Path('/tmp/sway.conf')
    config.write_text('output * resolution 1280x720\n')
    env = dict(os.environ, WLR_BACKENDS='headless', WLR_HEADLESS_OUTPUTS='1', WLR_RENDERER='pixman', WLR_LIBINPUT_NO_DEVICES='1')
    processes = []
    logs = [Path('/tmp/compositor.log'), Path('/tmp/quickshell.log')]
    try:
        with logs[0].open('w') as log:
            compositor = subprocess.Popen([sway, '-c', str(config)], stdout=log, stderr=subprocess.STDOUT, env=env)
        processes.append(compositor)
        def display_socket():
            return next((p.name for p in sorted(runtime.glob('wayland-*')) if stat.S_ISSOCK(p.stat().st_mode)), None)
        display = wait_for(display_socket, compositor, 12, 'headless Wayland display')
        env['WAYLAND_DISPLAY'] = display
        with logs[1].open('w') as log:
            shell = subprocess.Popen([qs, '-p', '/config/shell.qml'], stdout=log, stderr=subprocess.STDOUT, env=env)
        processes.append(shell)
        def ipc(*args):
            result = subprocess.run([qs, '-p', '/config/shell.qml', 'ipc', 'call', 'panel', *args], env=env, text=True, capture_output=True, timeout=3)
            if result.returncode:
                return None
            for line in reversed(result.stdout.splitlines()):
                try:
                    obj = json.loads(line)
                    if isinstance(obj, dict): return obj
                except ValueError:
                    pass
            return None
        def ok(*args):
            result = ipc(*args)
            return result if result and result.get('ok') else None
        wait_for(lambda: ok('list'), shell, 25, 'native shell IPC')
        wait_for(lambda: ok('launch'), shell, 12, 'open global launcher')
        def annotation_result():
            result = ok('palette', 'annotatite')
            return result if result and result.get('first') == {'kind':'action','id':'annotation'} else None
        wait_for(annotation_result, shell, 10, 'actual QML annotation search')
        if not ok('launch'):
            raise RuntimeError('duplicate launcher request failed')
        state = ok('state')
        if not state or state.get('panel') != 'launcher' or state.get('query') != 'annotatite':
            raise RuntimeError(f'duplicate launcher request lost query or closed panel: {state}')
        focus = ok('focus')
        print('Native panel focus (Sway, informational):', json.dumps(focus))
        if not ok('open', 'files'):
            raise RuntimeError('file panel open failed')
        wait_for(lambda: (ok('state') or {}).get('panel') == 'files', shell, 8, 'file panel state')
        if not ok('open', 'player'):
            raise RuntimeError('media panel open failed')
        wait_for(lambda: (ok('state') or {}).get('panel') == 'player', shell, 8, 'media panel state')
        if not ok('open', 'assistant'):
            raise RuntimeError('assistant panel open failed')
        wait_for(lambda: (ok('focus') or {}).get('focus', {}).get('contentLoaded'), shell, 8, 'assistant panel load')
        wait_for(lambda: (ok('focus') or {}).get('focus', {}).get('entryFocused'), shell, 8, 'assistant composer focus')
        if not ok('close'):
            raise RuntimeError('panel close failed')
        print('HEADLESS native startup / global palette / duplicate open / file panel / media panel / assistant composer: PASS')
        print('Hyprland focus-grab and frame timing are not established by this Sway test.')
        return 0
    except (RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f'HEADLESS FAIL: {exc}', file=sys.stderr)
        for path in logs:
            if path.exists():
                print(f'--- {path.name} ---', file=sys.stderr)
                print('\n'.join(path.read_text(errors='replace').splitlines()[-180:]), file=sys.stderr)
        return 1
    finally:
        for process in reversed(processes):
            if process.poll() is None:
                process.terminate()
                try: process.wait(timeout=3)
                except subprocess.TimeoutExpired: process.kill(); process.wait()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--inside', action='store_true', help=argparse.SUPPRESS)
    parser.add_argument('--qs', help=argparse.SUPPRESS)
    parser.add_argument('--sway', help=argparse.SUPPRESS)
    args = parser.parse_args()
    try:
        return inside(args.qs, args.sway) if args.inside else sandbox()
    except (RuntimeError, OSError, subprocess.TimeoutExpired) as exc:
        print(f'HEADLESS FAIL: {exc}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
