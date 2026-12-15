#!/usr/bin/env python3
"""Single PTY session, with a bounded VT screen and JSON-lines frontend protocol.

Only explicit user input reaches the PTY. No shell command interpolation.
The parent owns the child and closes its controlling terminal on EOF or exit.
"""
import argparse
import errno
import fcntl
import json
import os
import pty
import select
import signal
import struct
import sys
import termios
import time

from terminal_frame import Frames, transcript
from terminal_dependencies import activate_local

MAX_INPUT = 65536
MAX_REQUEST = 2147483647


def dimensions(cols, rows):
    return max(10, min(180, int(cols))), max(4, min(60, int(rows)))


def resize(fd, cols, rows):
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack('HHHH', rows, cols, 0, 0))


def emit(kind, **data):
    print(json.dumps({'kind': kind, **data}, ensure_ascii=True), flush=True)


def request_id(event):
    value = event.get('request')
    return value if type(value) is int and 0 < value <= MAX_REQUEST else None


def shell_directory(pid):
    """Read the session shell's cwd, never the foreground job's cwd."""
    proc = f'/proc/{pid}/cwd'
    try:
        directory = os.readlink(proc)
        if not os.path.isabs(directory) or len(directory.encode('utf-16-le')) > 8192:
            raise ValueError('Invalid shell directory')
        # A deleted directory may still have a /proc symlink; verify the
        # directory is accessible by its returned name and is the same inode.
        if not os.path.isdir(directory) or not os.path.samestat(os.stat(proc), os.stat(directory)):
            raise ValueError('Shell directory no longer exists')
        return dict(directory=directory, error='')
    except (OSError, ValueError, UnicodeError):
        return dict(directory='', error='Could not resolve the shell working directory')


def stop_child(pid, fd):
    # Closing the controlling PTY also hangs up foreground jobs. Explicitly
    # signal the shell's session leader and reap it, even on frontend EOF.
    try:
        os.close(fd)
    except OSError:
        pass
    try:
        os.kill(pid, signal.SIGHUP)
    except ProcessLookupError:
        pass
    until = time.monotonic() + .4
    while time.monotonic() < until:
        try:
            if os.waitpid(pid, os.WNOHANG)[0]:
                return
        except ChildProcessError:
            return
        time.sleep(.02)
    try:
        os.kill(pid, signal.SIGKILL)
        os.waitpid(pid, 0)
    except (ProcessLookupError, ChildProcessError):
        pass


def run(cols, rows, cwd, rate, history=1000):
    try:
        activate_local()
        import pyte
    except ImportError:
        emit('error', message='Install python-pyte or run make terminal-deps.')
        return 2
    cols, rows = dimensions(cols, rows)
    screen = pyte.HistoryScreen(cols, rows, history=max(0, min(5000, history)))
    frames = Frames()
    stream = pyte.ByteStream(screen)
    # pyte emits terminal query replies via this hook (e.g. cursor position).
    pid, fd = pty.fork()
    if pid == 0:
        try:
            resize(0, cols, rows)
            os.chdir(cwd or os.path.expanduser('~'))
            shell = os.environ.get('SHELL') or '/bin/sh'
            os.environ['TERM'] = 'vt100'  # advertise only the supported baseline
            os.environ.pop('COLORTERM', None)
            os.execv(shell, [shell, '-i'])
        except OSError as exc:
            os.write(2, str(exc).encode(errors='replace'))
            os._exit(127)
    os.set_blocking(fd, False)
    queued = bytearray()
    incoming = bytearray()
    visible, dirty, last = True, True, 0.0
    rate = max(10, min(60, rate))
    stopping = False

    def reply(data):
        if len(queued) < MAX_INPUT:
            queued.extend(data.encode()[:MAX_INPUT-len(queued)])

    screen.write_process_input = reply

    def terminate(*_):
        nonlocal stopping
        stopping = True

    signal.signal(signal.SIGTERM, terminate)
    signal.signal(signal.SIGHUP, terminate)
    try:
        emit('ready')
        while not stopping:
            now = time.monotonic()
            if visible and dirty and now - last >= 1 / rate:
                emit('screen', **frames.frame(screen, cols, rows))
                dirty, last = False, now
            timeout = max(0, 1/rate - (now-last)) if visible and dirty else None
            readable, writable, _ = select.select([fd, 0], [fd] if queued else [], [], min(timeout, .25) if timeout is not None else .25)
            if fd in writable:
                try:
                    del queued[:os.write(fd, queued)]
                except BlockingIOError:
                    pass
            if fd in readable:
                try:
                    chunk = os.read(fd, 32768)
                except OSError as exc:
                    if exc.errno == errno.EIO:
                        break
                    raise
                if not chunk:
                    break
                stream.feed(chunk)
                dirty = True
            if 0 in readable:
                data = os.read(0, 32768)
                if not data:
                    break
                incoming.extend(data)
                while b'\n' in incoming:
                    raw, _, rest = incoming.partition(b'\n')
                    incoming = bytearray(rest)
                    if len(raw) > MAX_INPUT * 4:
                        continue
                    try:
                        event = json.loads(raw)
                        kind = event.get('kind')
                        if kind == 'input' and isinstance(event.get('text'), str):
                            frames.offset = 0
                            dirty = True
                            reply(event['text'])
                        elif kind == 'resize':
                            new_cols, new_rows = dimensions(event['columns'], event['rows'])
                            if (new_cols, new_rows) != (cols, rows):
                                cols, rows = new_cols, new_rows
                                screen.resize(lines=rows, columns=cols)
                                frames.reset()
                                resize(fd, cols, rows)
                                dirty = True
                        elif kind == 'rate':
                            rate = max(10, min(60, int(event['value'])))
                        elif kind == 'visible':
                            visible, dirty = bool(event.get('value')), True
                            frames.reset()
                        elif kind == 'scroll':
                            frames.scroll(max(-5000, min(5000, int(event['amount']))), len(screen.history.top))
                            dirty = True
                        elif kind == 'resync':
                            frames.reset()
                            dirty = True
                        elif kind == 'history' and visible:
                            request = request_id(event)
                            if request is not None:
                                emit('history', request=request, **transcript(screen, cols, rows))
                        elif kind == 'cwd' and visible:
                            request = request_id(event)
                            if request is not None:
                                emit('cwd', request=request, **shell_directory(pid))
                        elif kind == 'stop':
                            stopping = True
                            break
                    except (ValueError, TypeError, KeyError, AttributeError, UnicodeError):
                        continue
                if len(incoming) > MAX_INPUT * 4:
                    break
        if visible:
            emit('screen', **frames.frame(screen, cols, rows, closed=True))
    finally:
        stop_child(pid, fd)
    emit('closed')
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--columns', type=int, default=80)
    parser.add_argument('--rows', type=int, default=24)
    parser.add_argument('--cwd', default='')
    parser.add_argument('--rate', type=int, default=30)
    parser.add_argument('--history', type=int, default=1000)
    args = parser.parse_args()
    try:
        return run(args.columns, args.rows, args.cwd, args.rate, args.history)
    except (OSError, ValueError) as exc:
        emit('error', message=str(exc))
        return 1


if __name__ == '__main__':
    sys.exit(main())
