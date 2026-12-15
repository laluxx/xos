#!/usr/bin/env python3
"""Run black-box PTY contracts against a user-built *real Monad* editor probe.

Probe protocol (documented in CHECKED_READLINE.org): a program that calls
IO.Readline.read-line-edited-result("edit> ") exactly once and prints either
<<MONAD_EDIT_OK:ASCII>> or <<MONAD_EDIT_EOF>>, then exits zero. The capture
is intentionally independent of program stdout color/ANSI redraw bytes.

This runner NEVER builds a substitute probe, NEVER interprets source as native
execution, and fails when the supplied executable is missing/nonconforming.
"""
from __future__ import annotations

import argparse
import errno
import os
from pathlib import Path
import select
import subprocess
import sys
import termios
import time

CASES = (
    ('insert-middle', b'ab\x1b[Dx\r', b'axb'),
    ('control-beginning', b'hi\x01X\n', b'Xhi'),
    ('kill-and-yank', b'abc\x02\x0b\x19\r', b'abc'),
    ('delete-forward', b'abc\x01\x04\r', b'bc'),
    ('ctrl-d-at-empty', b'\x04', None),
)


def run_case(probe: Path, name: str, payload: bytes, expected: bytes | None, timeout: float) -> None:
    import pty
    master, slave = pty.openpty()
    proc = None
    try:
        before = termios.tcgetattr(slave)
        proc = subprocess.Popen([str(probe)], stdin=slave, stdout=slave,
                                stderr=slave, close_fds=True, start_new_session=True)
        received = bytearray()
        deadline = time.monotonic() + timeout
        sent = False
        while time.monotonic() < deadline:
            readable, _, _ = select.select([master], [], [], min(0.2, max(0, deadline-time.monotonic())))
            if readable:
                try:
                    chunk = os.read(master, 8192)
                except OSError as exc:
                    if exc.errno == errno.EIO and proc.poll() is not None:
                        break
                    raise
                if not chunk:
                    break
                received.extend(chunk)
            # The checked editor prints the prompt *before* TCSETS. Waiting
            # for cbreak is essential: writing early would let the canonical
            # line discipline consume/echo escape and Ctrl-D bytes.
            if not sent and b'edit> ' in received:
                attrs = termios.tcgetattr(slave)
                if not (attrs[3] & (termios.ICANON | termios.ECHO)):
                    os.write(master, payload)
                    sent = True
        if proc.poll() is None:
            proc.kill()
            proc.wait(timeout=2)
            raise AssertionError(f'{name}: timeout; output={bytes(received)!r}')
        if not sent:
            raise AssertionError(f'{name}: native probe never emitted prompt; output={bytes(received)!r}')
        if proc.returncode != 0:
            raise AssertionError(f'{name}: native probe exited {proc.returncode}; output={bytes(received)!r}')
        marker = (b'<<MONAD_EDIT_EOF>>' if expected is None
                  else b'<<MONAD_EDIT_OK:' + expected + b'>>')
        if marker not in received:
            raise AssertionError(f'{name}: missing {marker!r} in {bytes(received)!r}')
        restored = termios.tcgetattr(slave)
        if restored != before:
            raise AssertionError(f'{name}: termios not restored: before={before!r}; after={restored!r}')
        print(f'PASS: {name} — marker and termios restoration')
    finally:
        if proc is not None and proc.poll() is None:
            proc.kill()
            proc.wait(timeout=2)
        os.close(master)
        os.close(slave)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('probe', help='compiled executable implementing the documented protocol')
    parser.add_argument('--timeout', type=float, default=8.0)
    args = parser.parse_args()
    probe = Path(args.probe).expanduser().resolve()
    if not probe.is_file() or not os.access(probe, os.X_OK):
        print(f'BLOCKED: native editor probe missing or nonexecutable: {probe}', file=sys.stderr)
        return 2
    for name, payload, expected in CASES:
        try:
            run_case(probe, name, payload, expected, args.timeout)
        except (AssertionError, OSError, subprocess.SubprocessError) as exc:
            print(f'FAIL: {exc}', file=sys.stderr)
            return 1
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
