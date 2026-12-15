#!/usr/bin/env python3
"""Single managed noninteractive shell job. Bounded output, process-group cancellation."""
import codecs
import json
import os
import selectors
import signal
import subprocess
import sys
import time

TAIL = 16384
INTERVAL = .1


def emit(kind, **data):
    print(json.dumps({'kind': kind, **data}, ensure_ascii=True), flush=True)


def run(command):
    stopping = False
    child = None

    def stop(*_):
        nonlocal stopping
        stopping = True

    # A self-pipe wakes select on cancellation and child exit. Quiet jobs
    # block instead of waking ten times a second to check status.
    wake_read, wake_write = os.pipe2(os.O_NONBLOCK | os.O_CLOEXEC)
    old_wakeup = signal.set_wakeup_fd(wake_write)
    signal.signal(signal.SIGTERM, stop)
    signal.signal(signal.SIGINT, stop)
    signal.signal(signal.SIGCHLD, lambda *_: None)
    # Deliberately invoke shell syntax only for the text the user submitted.
    shell = os.environ.get('SHELL', '/bin/sh')
    if not os.path.isabs(shell) or not os.access(shell, os.X_OK):
        shell = '/bin/sh'
    def kill_group(sig):
        if child is not None:
            try:
                os.killpg(child.pid, sig)
            except ProcessLookupError:
                pass
    try:
        child = subprocess.Popen([shell, '-c', command], stdin=subprocess.DEVNULL,
                                 stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                 start_new_session=True, cwd=os.path.expanduser('~'))
        emit('started')
        decoder = codecs.getincrementaldecoder('utf-8')('replace')
        pending = ''
        dropped = 0
        last = time.monotonic()
        deadline = None
        eof = False
        with selectors.DefaultSelector() as selector:
            selector.register(child.stdout, selectors.EVENT_READ, 'output')
            selector.register(wake_read, selectors.EVENT_READ, 'signal')
            # The owner holds stdin open. EOF means the owner disappeared.
            selector.register(sys.stdin.buffer, selectors.EVENT_READ, 'owner')
            while True:
                now = time.monotonic()
                if stopping and deadline is None:
                    kill_group(signal.SIGTERM)
                    deadline = now + 1.5
                if deadline is not None and now >= deadline:
                    kill_group(signal.SIGKILL)
                    break
                if child.poll() is not None and (eof or deadline is None):
                    # A shell that exits can leave descendants holding the pipe.
                    # Stop that managed group rather than wait indefinitely.
                    if eof: break
                    if deadline is None: deadline = now + .25
                # No periodic timeout while quiet. Flush only accumulated output;
                # cancellation deadlines still fire even if all pipes are quiet.
                waits = []
                if pending or dropped:
                    waits.append(max(0, last + INTERVAL - now))
                if deadline is not None:
                    waits.append(max(0, deadline - now))
                for key, _ in selector.select(min(waits) if waits else None):
                    if key.data == 'signal':
                        try: os.read(wake_read, 4096)
                        except BlockingIOError: pass
                    elif key.data == 'owner':
                        if not os.read(key.fd, 4096):
                            stopping = True
                            selector.unregister(key.fileobj)
                    else:
                        chunk = os.read(key.fd, 8192)
                        if not chunk:
                            selector.unregister(key.fileobj)
                            eof = True
                            pending += decoder.decode(b'', final=True)
                        else:
                            pending += decoder.decode(chunk)
                        if len(pending) > TAIL:
                            dropped += len(pending) - TAIL
                            pending = pending[-TAIL:]
                now = time.monotonic()
                if now - last >= INTERVAL:
                    if pending or dropped: emit('output', text=pending, dropped=dropped)
                    pending, dropped, last = '', 0, now
            if pending or dropped: emit('output', text=pending[-TAIL:], dropped=dropped)
        code = child.wait(timeout=2)
        emit('finished', code=code, cancelled=stopping)
    except (OSError, subprocess.SubprocessError, BrokenPipeError) as exc:
        kill_group(signal.SIGKILL)
        if child is not None:
            child.wait()
        try: emit('failed', message=str(exc)[:240])
        except BrokenPipeError: pass
        return 1
    finally:
        # No unmanaged descendants in the original group after the wrapper exits.
        kill_group(signal.SIGKILL)
        signal.set_wakeup_fd(old_wakeup)
        os.close(wake_read)
        os.close(wake_write)
    return 0


if __name__ == '__main__':
    if len(sys.argv) != 2 or not sys.argv[1].strip() or len(sys.argv[1]) > 8192:
        sys.exit(2)
    sys.exit(run(sys.argv[1]))
