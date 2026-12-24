#!/usr/bin/env python3
"""Build and start awww-daemon from the shell's persisted daemon settings."""
import argparse
import json
import os
from pathlib import Path
import shlex
import subprocess
import sys
import time


FORMATS = {'argb', 'abgr', 'rgb', 'bgr'}
LAYERS = {'background', 'bottom'}


def settings_path():
    state = os.environ.get('XDG_STATE_HOME') or str(Path.home() / '.local/state')
    return Path(state) / 'quickshell/settings.json'


def load_settings(path=None):
    try:
        settings = json.loads(Path(path or settings_path()).read_text(encoding='utf-8'))
    except FileNotFoundError:
        return {}
    if not isinstance(settings, dict):
        raise ValueError('shell settings must be a JSON object')
    return settings


def daemon_arguments(settings):
    image_format = settings.get('awwwFormat', 'argb')
    layer = settings.get('awwwLayer', 'background')
    namespace = settings.get('awwwNamespace', '')
    no_cache = settings.get('awwwNoCache', False)
    quiet = settings.get('awwwQuiet', False)
    if image_format not in FORMATS:
        raise ValueError(f'not an awww shared-memory format: {image_format!r}')
    if layer not in LAYERS:
        raise ValueError(f'not an awww wallpaper layer: {layer!r}')
    if not isinstance(namespace, str):
        raise ValueError('awwwNamespace must be a string')
    if type(no_cache) is not bool or type(quiet) is not bool:
        raise ValueError('awwwNoCache and awwwQuiet must be booleans')
    command = ['awww-daemon', '--format', image_format, '--layer', layer]
    if namespace:
        command.extend(['--namespace', namespace])
    if no_cache:
        command.append('--no-cache')
    if quiet:
        command.append('--quiet')
    return command


def daemon_ready(namespace, run=subprocess.run):
    command = ['awww', 'query', '--json']
    if namespace:
        command.extend(['--namespace', namespace])
    try:
        result = run(command, capture_output=True, timeout=3, check=False)
    except (OSError, subprocess.SubprocessError):
        return False
    return result.returncode == 0


def ensure_started(settings, *, run=subprocess.run, popen=subprocess.Popen,
                   sleep=time.sleep, monotonic=time.monotonic, timeout=5):
    command = daemon_arguments(settings)
    namespace = settings.get('awwwNamespace', '')
    if daemon_ready(namespace, run):
        return False
    process = popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.PIPE,
                    stderr=subprocess.STDOUT, text=True, start_new_session=True)
    deadline = monotonic() + timeout
    while monotonic() < deadline:
        if daemon_ready(namespace, run):
            return True
        if process.poll() is not None:
            output, _ = process.communicate()
            if daemon_ready(namespace, run):
                return True
            raise RuntimeError(output.strip() or f'awww-daemon exited {process.returncode}')
        sleep(min(.1, max(0, deadline - monotonic())))
    if process.poll() is None:
        process.terminate()
        try:
            output, _ = process.communicate(timeout=1)
        except subprocess.TimeoutExpired:
            process.kill()
            output, _ = process.communicate()
    else:
        output, _ = process.communicate()
    if daemon_ready(namespace, run):
        return True
    raise RuntimeError(output.strip() or 'awww-daemon did not become ready')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--settings', type=Path, help='settings JSON override for testing')
    commands = parser.add_subparsers(dest='command', required=True)
    commands.add_parser('args', help='print the resolved daemon command')
    commands.add_parser('start', help='start a daemon only if this namespace is not ready')
    args = parser.parse_args()
    try:
        settings = load_settings(args.settings)
        if args.command == 'args':
            print(shlex.join(daemon_arguments(settings)))
        else:
            started = ensure_started(settings)
            print('awww-daemon ready' if started else 'awww-daemon already ready')
        return 0
    except (OSError, ValueError, RuntimeError) as error:
        print(f'awww daemon setup failed: {error}', file=sys.stderr)
        return 1


if __name__ == '__main__':
    sys.exit(main())
