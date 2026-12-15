#!/usr/bin/env python3
"""Cycle 10 independent reference and source-contract tests.

These tests do NOT execute Monad. Pipe and pseudoterminal tests exercise the
host's OS behavior; only run_cycle10_native.sh can verify the Monad source.
"""

from __future__ import annotations

from collections import deque
import os
from pathlib import Path
import pty
import random
import re
import select
import termios
import unittest

ROOT = Path(__file__).resolve().parents[1]
CONSOLE = (ROOT / 'IO/Console.mon').read_text(encoding='utf-8')
READLINE = (ROOT / 'IO/Readline.mon').read_text(encoding='utf-8')
IO = (ROOT / 'IO.mon').read_text(encoding='utf-8')


def definition(text: str, name: str) -> str:
    match = re.search(rf'(?m)^define {re.escape(name)}\s*::', text)
    if match is None:
        raise AssertionError(f'missing Monad definition: {name}')
    trailing = re.search(r'(?m)^(?:define |tests\s*$)', text[match.end():])
    end = match.end() + trailing.start() if trailing else len(text)
    return text[match.start():end]


class SourceContract(unittest.TestCase):
    def test_public_signatures_have_structured_io_effects(self):
        for signature in (
            'read-line-bytes-fd-result :: Int -io-> Either IOError [Int]',
            'read-prompted-line-fd-result :: Int -> Int -> String -io-> Either IOError [Int]',
            'read-prompted-stdin-result :: String -io-> Either IOError [Int]',
        ):
            self.assertIn('define ' + signature, CONSOLE)
        for signature in (
            'read-line-with-prompt-result :: String -io-> Either IOError [Int]',
            'read-line-result :: () -io-> Either IOError [Int]',
        ):
            self.assertIn('define ' + signature, READLINE)
        for name in ('readline-status', 'read-line-bytes-fd', 'read-line',
                     'read-line-with-prompt'):
            self.assertIn(name, READLINE.split('module IO.Readline', 1)[1].split('define readline-saved-termios', 1)[0])

    def test_byte_io_is_checked_and_no_sentinel_laundered(self):
        self.assertIn('read-byte-result fd', definition(CONSOLE, 'read-line-byte-loop'))
        step = definition(CONSOLE, 'read-line-byte-step')
        self.assertIn('[Left error] -> finish-line-read-error error reversed', step)
        self.assertIn('= byte 10', step)
        self.assertIn('read-line-byte-loop fd (prepend byte reversed)', step)
        self.assertNotIn('read-byte fd', step)
        self.assertIn('(Left IOEndOfInput)', IO)
        self.assertIn('(IOStatus status)', IO)

    def test_no_quadratic_append_or_eager_eof_success(self):
        loop = definition(CONSOLE, 'read-line-byte-loop')
        step = definition(CONSOLE, 'read-line-byte-step')
        for value in (loop, step):
            self.assertNotIn('snoc ', value)
            self.assertNotIn('append ', value)
            self.assertNotIn('reverse ', value)
        self.assertIn('[] -> Left IOEndOfInput', definition(CONSOLE, 'finish-eof-line'))
        self.assertIn('reversed -> Right (reverse reversed)', definition(CONSOLE, 'finish-eof-line'))
        self.assertIn('[13|reversed] -> Right (reverse reversed)', definition(CONSOLE, 'finish-terminated-line'))
        self.assertIn('error _ -> Left error', definition(CONSOLE, 'finish-line-read-error'))

    def test_prompt_fails_before_read_and_retries_partial_writes(self):
        prompt = definition(CONSOLE, 'read-prompted-line-fd-result')
        self.assertIn('after-prompt-write input-fd (write-text-all-result output-fd prompt)', prompt)
        then = definition(CONSOLE, 'after-prompt-write')
        self.assertIn('[Left error] -> Left error', then)
        self.assertIn('[Right _] -> read-line-bytes-fd-result input-fd', then)
        self.assertIn('write-text-all-loop', IO)
        self.assertIn('IOWriteNoProgress', IO)

    def test_no_termios_changes_or_hidden_fd_close(self):
        safe_code = CONSOLE + '\n' + definition(READLINE, 'read-line-with-prompt-result')
        for name in ('sys-close', 'TCSETS', 'begin-line-editing', 'finish-line-editing',
                     'readline-status', 'set! readline', 'write-byte stdout'):
            self.assertNotIn(name, safe_code)
        self.assertIn('Console.read-prompted-stdin-result prompt',
                      definition(READLINE, 'read-line-with-prompt-result'))
        self.assertIn('read-line-with-prompt-result ""', definition(READLINE, 'read-line-result'))

    def test_embedded_monad_assertions_serialize_both_outcomes(self):
        suite = CONSOLE.split('  :line-framing:', 1)[1].split('  :line-framing:', 1)[0]
        self.assertEqual(suite.count('assert-eq '), 8)
        for phrase in ('CRLF', 'Blank line', 'Bare CR', 'NUL', 'Immediate EOF',
                       'Read error'):
            self.assertIn(phrase, suite)


class ReadFailure(Exception):
    pass


class WriteFailure(Exception):
    pass


class ByteInput:
    """One-byte input; read errors are different from EOF."""
    def __init__(self, content: bytes, *, error_at: int | None = None):
        self.data = content
        self.at = 0
        self.attempts = 0
        self.error_at = error_at
        self.closed = False

    def read(self):
        self.attempts += 1
        if self.at == self.error_at:
            raise ReadFailure(self.at)
        if self.at >= len(self.data):
            return None
        value = self.data[self.at]
        self.at += 1
        return value


class ByteOutput:
    """An exact-write driver which simulates partial and failed writes."""
    def __init__(self, *, max_chunk=3, fail_at=None, zero_at=None):
        self.content = bytearray()
        self.calls = 0
        self.max_chunk = max_chunk
        self.fail_at = fail_at
        self.zero_at = zero_at

    def write(self, data):
        self.calls += 1
        if self.calls == self.fail_at:
            raise WriteFailure(self.calls)
        if self.calls == self.zero_at:
            return 0
        part = data[:self.max_chunk]
        self.content.extend(part)
        return len(part)


def acquire_line(source):
    """Independent model of read-line-byte-loop and its pure termination rules."""
    acc = deque()
    while True:
        value = source.read()
        if value is None:
            if not acc:
                return ('eof', b'')
            return ('ok', bytes(reversed(acc)))
        if value == 10:
            if acc and acc[0] == 13:
                acc.popleft()
            return ('ok', bytes(reversed(acc)))
        acc.appendleft(value)


def prompt_then_read(source, sink, prompt):
    cursor = 0
    while cursor < len(prompt):
        result = sink.write(prompt[cursor:])
        if result == 0:
            return ('no-progress', None)
        cursor += result
    return acquire_line(source)


class InjectedTransitions(unittest.TestCase):
    def test_eof_blank_final_suffix_crlf_and_binary(self):
        cases = (
            (b'', ('eof', b'')),
            (b'\n', ('ok', b'')),
            (b'\r\n', ('ok', b'')),
            (b' \t\x00\xff\r\n', ('ok', b' \t\x00\xff')),
            (b'hello', ('ok', b'hello')),
            (b'hello\r', ('ok', b'hello\r')),
            (b'hi\r\r\n', ('ok', b'hi\r')),
            (b'hi\rmore\n', ('ok', b'hi\rmore')),
            (b'\xc3\x28\n', ('ok', b'\xc3\x28')),
        )
        for raw, outcome in cases:
            with self.subTest(raw=raw):
                channel = ByteInput(raw)
                self.assertEqual(acquire_line(channel), outcome)
                self.assertFalse(channel.closed)

    def test_consecutive_lines_and_borrowed_descriptor(self):
        channel = ByteInput(b'\nA\r\n B \nfinal\r')
        self.assertEqual(acquire_line(channel), ('ok', b''))
        self.assertEqual(acquire_line(channel), ('ok', b'A'))
        self.assertEqual(acquire_line(channel), ('ok', b' B '))
        self.assertEqual(acquire_line(channel), ('ok', b'final\r'))
        self.assertEqual(acquire_line(channel), ('eof', b''))
        self.assertFalse(channel.closed)

    def test_read_error_with_partial_data_never_succeeds(self):
        for size in (0, 1, 5, 31):
            channel = ByteInput(b'A' * size + b'\n', error_at=size)
            with self.subTest(fault=size), self.assertRaises(ReadFailure):
                acquire_line(channel)

    def test_exact_prompt_partial_writes_and_nonascii_bytes(self):
        channel = ByteInput(b' yes \n')
        sink = ByteOutput(max_chunk=1)
        prompt = 'M-x: ☺ '.encode('utf-8')
        result = prompt_then_read(channel, sink, prompt)
        self.assertEqual(result, ('ok', b' yes '))
        self.assertEqual(bytes(sink.content), prompt)
        self.assertEqual(sink.calls, len(prompt))

    def test_prompt_write_fault_and_no_progress_do_not_consume_input(self):
        for kind in ('fail', 'zero'):
            source = ByteInput(b'never touched\n')
            sink = ByteOutput(max_chunk=2, **{kind + '_at': 2})
            if kind == 'fail':
                with self.assertRaises(WriteFailure):
                    prompt_then_read(source, sink, b'prompt> ')
            else:
                self.assertEqual(prompt_then_read(source, sink, b'prompt> '),
                                 ('no-progress', None))
            self.assertEqual(source.attempts, 0)
            self.assertEqual(source.at, 0)

    def test_empty_prompt_performs_no_output_syscalls(self):
        source = ByteInput(b'ok\n')
        sink = ByteOutput()
        self.assertEqual(prompt_then_read(source, sink, b''), ('ok', b'ok'))
        self.assertEqual(sink.calls, 0)

    def test_randomized_against_independent_reference(self):
        rng = random.Random(0xC0A5010)
        for _ in range(2000):
            raw = rng.randbytes(rng.randrange(160))
            prompt = rng.randbytes(rng.randrange(24))
            source = ByteInput(raw)
            sink = ByteOutput(max_chunk=rng.randrange(1, 12))
            result = prompt_then_read(source, sink, prompt)
            first_line = raw.split(b'\n', 1)[0]
            if b'\n' in raw and first_line.endswith(b'\r'):
                first_line = first_line[:-1]
            expected = ('ok', first_line) if raw else ('eof', b'')
            self.assertEqual(result, expected)
            self.assertEqual(bytes(sink.content), prompt)
            self.assertEqual(source.at, len(raw.split(b'\n', 1)[0]) + 1
                             if b'\n' in raw else len(raw))


class OsBoundaryModel(unittest.TestCase):
    """Actual host descriptors, but deliberately NOT the Monad implementation."""

    def test_pipe_reading_and_resume(self):
        reader, writer = os.pipe()
        self.addCleanup(os.close, reader)
        payload = b'  prefix \n\r\nlast\r'
        os.write(writer, payload)
        os.close(writer)
        def receive():
            b = os.read(reader, 1)
            return b[0] if b else None
        class Source:
            read = lambda self: receive()
        self.assertEqual(acquire_line(Source()), ('ok', b'  prefix '))
        self.assertEqual(acquire_line(Source()), ('ok', b''))
        self.assertEqual(acquire_line(Source()), ('ok', b'last\r'))
        self.assertEqual(acquire_line(Source()), ('eof', b''))
        self.assertEqual(os.fstat(reader).st_mode != 0, True)

    @unittest.skipUnless(os.name == 'posix', 'PTY/termios require POSIX')
    def test_canonical_pty_preserves_attributes_and_blank_lines(self):
        master, slave = pty.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        previous = termios.tcgetattr(slave)
        class Source:
            def read(self):
                if not select.select([slave], [], [], 2.0)[0]:
                    raise AssertionError('PTY read did not become ready')
                result = os.read(slave, 1)
                return result[0] if result else None
        try:
            os.write(master, b'  tty line  \n')
            self.assertEqual(acquire_line(Source()), ('ok', b'  tty line  '))
            os.write(master, b'\n')
            self.assertEqual(acquire_line(Source()), ('ok', b''))
        finally:
            self.assertEqual(termios.tcgetattr(slave), previous)


if __name__ == '__main__':
    unittest.main(verbosity=2)
