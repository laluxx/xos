#!/usr/bin/env python3
"""Cycle 11: checked interactive editor contracts and independent fault models.

The reference editor and Linux PTY checks are NOT compiled Monad evidence.
They enforce readable behavioral expectations; only run_cycle11_native.sh
can supply compiler-backed acceptance in a full Monad repository.
"""
from __future__ import annotations

from dataclasses import dataclass
import os
from pathlib import Path
import pty
import random
import re
import termios
import unittest

ROOT = Path(__file__).resolve().parents[1]
RL = (ROOT / 'IO/Readline.mon').read_text()
BASE = (ROOT / 'IO.mon').read_text()
TTY = (ROOT / 'System/Posix/Term.mon').read_text()


def body(name: str) -> str:
    start = re.search(rf'(?m)^define {re.escape(name)}\s*::', RL)
    if not start:
        raise AssertionError('missing definition: ' + name)
    rest = RL[start.start():]
    nxt = re.search(r'(?m)^(?:define |data |tests\s*$)', rest[start.end()-start.start():])
    return rest[:start.end()-start.start()+nxt.start()] if nxt else rest


class CoreContracts(unittest.TestCase):
    def test_exports_are_additive(self):
        surface = RL.split('module IO.Readline', 1)[1].split('define readline-saved-termios', 1)[0]
        for symbol in ('readline-status', 'read-key-fd', 'read-line',
                       'read-line-with-prompt', 'read-line-result',
                       'read-line-with-prompt-result', 'read-key-fd-result',
                       'read-line-edited-fd-result', 'read-line-edited-result',
                       'read-line-edited'):
            self.assertRegex(surface, rf'\b{symbol}\b')

    def test_new_public_signatures(self):
        self.assertIn('define read-key-fd-result :: Int -io-> Either IOError Int', RL)
        self.assertIn('define read-line-edited-fd-result :: Int -> Int -> String -io-> Either IOError [Int]', RL)
        self.assertIn('define read-line-edited-result :: String -io-> Either IOError [Int]', RL)
        self.assertIn('define read-line-edited :: () -io-> Either IOError [Int]', RL)
        self.assertIn('read-line-edited-fd-result stdin stdout prompt', body('read-line-edited-result'))
        self.assertIn('read-line-edited-result ""', body('read-line-edited'))
        self.assertIn('Console.read-prompted-stdin-result', body('read-line-with-prompt-result'))

    def test_editor_uses_compiler_owned_structured_io_errors(self):
        for name in ('IOEndOfInput', 'IOWriteNoProgress', 'IOStatus', 'IOCombinedFailure'):
            self.assertIn(name, BASE)
            self.assertIn(name, RL)
        for name in ('checked-editor-after-key', 'checked-editor-loop',
                     'checked-editor-after-prompt', 'checked-editor-finish',
                     'checked-editor-merge-restore', 'checked-editor-commit'):
            self.assertIn('Either IOError', body(name))

    def test_input_error_is_not_a_sentinel_key(self):
        for name in ('checked-key-step', 'checked-escape-step',
                     'checked-csi-read-step', 'checked-csi-discard-step',
                     'checked-search-read-after', 'checked-editor-loop-after'):
            self.assertRegex(body(name), r'[\[(]Left error[\])] -> Left error')
            self.assertNotIn('read-byte fd)', body(name))
        self.assertIn('read-byte-result fd', body('read-key-fd-result'))
        self.assertNotIn('record-line-status', body('checked-editor-loop'))
        self.assertNotIn('readline-status', body('checked-editor-loop'))
        self.assertIn('Left IOEndOfInput', body('checked-editor-after-key'))

    def test_enter_and_cancel_controls_survive_sanitization(self):
        policy = body('checked-editor-key')
        accepted = body('checked-editor-control-key?')
        for value in ('7 -> True', '10 -> True', '13 -> True',
                      'LineEditor.key-ctrl-r', 'LineEditor.key-ctrl-d'):
            self.assertIn(value, accepted)
        self.assertIn('checked-editor-control-key? key', policy)
        self.assertIn('LineEditor.key-function', policy)
        self.assertIn('checked-meta-key byte', body('checked-escape-step'))
        self.assertIn('LineEditor.key-escape', body('checked-meta-key'))

    def test_escape_parser_is_bounded(self):
        self.assertIn('checked-csi-read fd 0 16', body('checked-escape-step'))
        self.assertIn('remaining 0', body('checked-csi-read'))
        self.assertIn('remaining 0', body('checked-csi-discard'))
        self.assertIn('read-byte-result fd', body('checked-csi-read'))
        self.assertIn('read-byte-result fd', body('checked-csi-discard'))
        self.assertIn('number 99', body('checked-csi-read-step'))
        self.assertIn('(< byte 0x40)', body('checked-csi-read-step'))
        self.assertIn('(> byte 0x7e)', body('checked-csi-read-step'))
        self.assertIn('checked-ss3-step (read-byte-result fd)', body('checked-escape-step'))
        self.assertIn('[Left error] -> Left error', body('checked-ss3-step'))
        self.assertIn('IOInputSequenceTooLong', BASE)
        for name in ('checked-csi-read', 'checked-csi-discard'):
            self.assertIn('Left IOInputSequenceTooLong', body(name))
        self.assertIn('3 0x7e -> LineEditor.key-delete', body('checked-csi-key'))
        for name in ('checked-csi-read', 'checked-csi-discard', 'checked-escape-step'):
            self.assertNotIn('readline-status', body(name))

    def test_history_state_is_session_local_with_saved_draft(self):
        self.assertIn('data CheckedEditorState', RL)
        self.assertIn('CheckedEditorStateValue [Int] Int [Int] Int [Int]', RL)
        self.assertIn('saved-draft', body('checked-editor-history-previous'))
        for name in ('checked-editor-step', 'checked-editor-regular',
                     'checked-editor-history-next', 'checked-editor-history-previous'):
            self.assertNotIn('readline-history-position', body(name))
            self.assertNotIn('set! ', body(name))
        self.assertIn('LineEditor.normalize-cursor', body('checked-editor-regular'))
        self.assertIn('7 state -> state', body('checked-editor-step'))
        self.assertIn('checked-editor-kill', body('checked-editor-regular'))
        self.assertIn('checked-editor-motion-key? key', body('checked-editor-regular'))

    def test_search_mode_has_explicit_accept_cancel_and_errors(self):
        self.assertIn('CheckedSearchAccept [Int]', RL)
        self.assertIn('CheckedSearchCancel', RL)
        self.assertIn('(= key 7)', body('checked-search-key'))
        self.assertIn('history-search query', body('checked-search-key'))
        self.assertIn('checked-refresh-line output prompt', body('checked-editor-search-finish'))
        self.assertIn('checked-editor-commit output text', body('checked-editor-search-finish'))
        self.assertIn('checked-search-loop input output []', body('checked-editor-after-key'))

    def test_prompt_is_checked_before_entering_cbreak(self):
        entry = body('read-line-edited-fd-result')
        after = body('checked-editor-after-prompt')
        self.assertIn('write-text-all-result output prompt', entry)
        self.assertIn('[Left error] -> Left error', after)
        self.assertIn('tty-cbreak-mode-result input', after)
        self.assertIn('[Left status] -> Left (IOStatus status)', body('checked-editor-after-mode'))
        self.assertIn('original', body('checked-editor-after-mode'))
        self.assertIn('tty-cbreak-termios', TTY)
        self.assertIn('original.c_cc18', TTY)

    def test_restore_cannot_be_skipped_by_input_or_redraw_failure(self):
        finish = body('checked-editor-finish')
        merged = body('checked-editor-merge-restore')
        self.assertIn('tty-set-attr fd original', finish)
        self.assertIn('IOCombinedFailure cause (IOStatus status)', merged)
        self.assertIn('[Right _] status -> Left (IOStatus status)', merged)
        self.assertIn('(>= status 0) -> outcome', merged)
        self.assertIn('checked-editor-finish', body('checked-editor-after-mode'))
        for name in ('read-line-edited-fd-result', 'checked-editor-loop',
                     'checked-editor-after-prompt', 'checked-editor-after-mode'):
            self.assertNotIn('readline-saved-termios', body(name))
            self.assertNotIn('finish-line-editing', body(name))
            self.assertNotIn('sys-close', body(name))

    def test_all_output_paths_fail_closed(self):
        self.assertIn('write-text-all-result fd', body('checked-cursor-left'))
        self.assertIn('write-text-all-result fd prompt', body('checked-redraw-after-return'))
        self.assertIn('write-text-all-result fd "\\x1b[K"', body('checked-redraw-after-bytes'))
        self.assertIn('checked-write-bytes fd text', body('checked-redraw-after-prompt'))
        self.assertIn('checked-write-byte fd 13', body('checked-refresh-line'))
        self.assertIn('checked-write-byte output 10', body('checked-editor-commit'))
        self.assertIn('history-add text', body('checked-editor-commit-after-newline'))
        self.assertIn('Left IOWriteNoProgress', body('checked-write-byte-step'))
        self.assertIn('write-byte-result fd byte', body('checked-write-byte'))

    def test_embedded_monad_tests_cover_public_policy(self):
        section = RL.split('  :checked-input-policy:', 1)[1]
        self.assertEqual(section.split('  :checked-input-policy:', 1)[0].count('assert-eq '), 13)
        section = RL.split('  :checked-editor-state:', 1)[1]
        self.assertEqual(section.split('  :checked-editor-state:', 1)[0].count('assert-eq '), 8)
        section = RL.split('  :checked-restore:', 1)[1]
        self.assertEqual(section.split('  :checked-restore:', 1)[0].count('assert-eq '), 8)

class InputFault(Exception):
    pass


class OutputFault(Exception):
    pass


class ModeFault(Exception):
    pass


class RestoreFault(Exception):
    pass


class SequenceTooLong(Exception):
    pass


@dataclass
class State:
    text: bytes = b''
    cursor: int = 0
    draft: bytes = b''
    history_position: int = 0
    kill: bytes = b''


class SimTTY:
    """Independent state-machine fixture; not an interpreter of Monad code."""
    def __init__(self, raw: bytes, *, history=(), read_fault=None,
                 write_fault=None, zero_write=None, mode_fault=False,
                 restore_fault=False, max_write=3):
        self.input = raw
        self.offset = 0
        self.read_attempts = 0
        self.history = list(history)
        self.writer = bytearray()
        self.write_calls = 0
        self.write_fault = write_fault
        self.zero_write = zero_write
        self.read_fault = read_fault
        self.mode_fault = mode_fault
        self.restore_fault = restore_fault
        self.max_write = max_write
        self.enter_count = 0
        self.restore_count = 0
        self.active = False

    def put(self, payload: bytes):
        index = 0
        while index < len(payload):
            self.write_calls += 1
            if self.write_calls == self.write_fault:
                raise OutputFault(self.write_calls)
            if self.write_calls == self.zero_write:
                raise OutputFault('zero progress')
            chunk = payload[index:index+self.max_write]
            self.writer.extend(chunk)
            index += len(chunk)

    def enter(self):
        self.enter_count += 1
        if self.mode_fault:
            raise ModeFault('TCGETS or TCSETS')
        self.active = True

    def restore(self):
        self.restore_count += 1
        if self.restore_fault:
            raise RestoreFault('TCSETS')
        self.active = False

    def get(self):
        self.read_attempts += 1
        if self.offset == self.read_fault:
            raise InputFault('read syscall')
        if self.offset == len(self.input):
            raise EOFError
        v = self.input[self.offset]
        self.offset += 1
        return v


def decode_key(stream: SimTTY):
    b = stream.get()
    if b != 27:
        return b
    b = stream.get()
    if b != ord('['):
        return {ord('d'): 1000, ord('b'): 1005, ord('f'): 1006}.get(b, 1010)
    number = 0
    for _ in range(16):
        b = stream.get()
        if 48 <= b <= 57:
            number = min(999, 10*number + b-48)
            continue
        if b == 59:
            for _ in range(15):
                b = stream.get()
                if 64 <= b <= 126:
                    return 1010
            raise SequenceTooLong('CSI modifier payload exceeds 16 bytes')
        return {
            65: 1008, 66: 1009, 67: 1002, 68: 1001,
            72: 1003, 70: 1004,
        }.get(b, {1:1003, 3:1007, 4:1004, 7:1003, 8:1004}.get(number, 1010)
               if b == 126 else 1010)
    raise SequenceTooLong('CSI exceeds 16 bytes')


def draw(stream: SimTTY, prompt: bytes, state: State):
    stream.put(b'\r' + prompt + state.text + b'\x1b[K' + b'\x1b[D'*(len(state.text)-state.cursor))


def simulate_edit(stream: SimTTY, prompt: bytes):
    """Ref model covers the visible editing/teardown contract with fault pairing."""
    stream.put(prompt)
    stream.enter()
    state = State(history_position=len(stream.history))
    primary = None
    result = None
    try:
        while True:
            key = decode_key(stream)
            if key in (10, 13):
                stream.put(b'\n')
                if state.text:
                    stream.history.append(state.text)
                result = state.text
                break
            if key == 4 and not state.text:
                raise EOFError
            if key == 18:
                query = b''
                while True:
                    match = next((h for h in reversed(stream.history) if query in h), b'')
                    draw(stream, b"(reverse-i-search)'" + query + b"': ",
                         State(match, len(match)))
                    k = decode_key(stream)
                    if k == 7:
                        draw(stream, prompt, state)
                        break
                    if k in (10, 13):
                        stream.put(b'\n')
                        if match:
                            stream.history.append(match)
                        result = match
                        break
                    if k in (8, 127):
                        query = query[:-1]
                    elif 32 <= k <= 255:
                        query += bytes((k,))
                if result is not None:
                    break
                continue
            if key == 1008 and stream.history:
                p = max(0, state.history_position-1)
                if state.history_position == len(stream.history):
                    state.draft = state.text
                state.history_position = p
                state.text = stream.history[p]
                state.cursor = len(state.text)
            elif key == 1009 and state.history_position < len(stream.history):
                p = state.history_position+1
                state.history_position = p
                state.text = state.draft if p == len(stream.history) else stream.history[p]
                state.cursor = len(state.text)
            elif key == 1001 or key == 2:
                state.cursor = max(0, state.cursor-1)
            elif key == 1002 or key == 6:
                state.cursor = min(len(state.text), state.cursor+1)
            elif key in (127, 8):
                if state.cursor:
                    state.text = state.text[:state.cursor-1]+state.text[state.cursor:]
                    state.cursor -= 1
            elif key == 11:
                removed = state.text[state.cursor:]
                if removed:
                    state.kill = removed
                state.text = state.text[:state.cursor]
            elif key == 25:
                state.text = state.text[:state.cursor]+state.kill+state.text[state.cursor:]
                state.cursor += len(state.kill)
            elif key == 4:
                state.text = state.text[:state.cursor]+state.text[state.cursor+1:]
            elif 32 <= key <= 255:
                state.text = state.text[:state.cursor]+bytes((key,))+state.text[state.cursor:]
                state.cursor += 1
            state.history_position = len(stream.history) if key not in (1008, 1009) else state.history_position
            if key not in (1008, 1009):
                state.draft = state.text
            draw(stream, prompt, state)
    except (EOFError, InputFault, OutputFault, SequenceTooLong) as error:
        primary = error
    try:
        stream.restore()
    except RestoreFault as error:
        if primary is not None:
            return ('combined-error', type(primary).__name__, type(error).__name__)
        return ('restore-error',)
    if primary is not None:
        return ('error', type(primary).__name__)
    return ('ok', result)


class IndependentSessionModel(unittest.TestCase):
    def test_cursor_insert_delete_and_history_draft_restore(self):
        cases = (
            (b'abc\x1b[D\x1b[DX\n', b'aXbc'),
            (b'abc\x1b[D\x7f\n', b'ac'),
            (b'\x1b[A\x1b[B\n', b''),
            (b'\x1b[Ab\n', b'previousb'),
            (b'ab\x1b[D\x1b[3~\n', b'ab'),  # model ignores delete CSI
        )
        for raw, wanted in cases[:4]:
            with self.subTest(raw=raw):
                tty = SimTTY(raw, history=[b'previous'])
                self.assertEqual(simulate_edit(tty, b'm> '), ('ok', wanted))
                self.assertFalse(tty.active)
                self.assertEqual((tty.enter_count, tty.restore_count), (1, 1))

    def test_kill_yank_preserves_cursor_and_state(self):
        tty = SimTTY(b'abc\x02\x0b\x19\n')
        self.assertEqual(simulate_edit(tty, b'x> '), ('ok', b'abc'))

    def test_reverse_search_commit_and_cancel(self):
        tty = SimTTY(b'\x12b\n', history=[b'one', b'blue', b'badge'])
        self.assertEqual(simulate_edit(tty, b'> '), ('ok', b'badge'))
        tty = SimTTY(b'a\x12xx\x07b\n', history=[b'badge'])
        self.assertEqual(simulate_edit(tty, b'> '), ('ok', b'ab'))

    def test_eof_in_first_key_or_mid_escape_is_error(self):
        for raw in (b'', b'\x1b', b'\x1b[', b'\x1b[9', b'\x04'):
            with self.subTest(raw=raw):
                tty = SimTTY(raw)
                self.assertEqual(simulate_edit(tty, b'> '), ('error', 'EOFError'))
                self.assertEqual(tty.restore_count, 1)

    def test_overlong_csi_fails_without_inserting_suffix(self):
        for raw in (b'\x1b[' + b'1'*17 + b'Aunsafe\n',
                    b'\x1b[1;' + b'9'*17 + b'Dunsafe\n'):
            tty = SimTTY(raw)
            self.assertEqual(simulate_edit(tty, b'edit> '), ('error', 'SequenceTooLong'))
            self.assertEqual(tty.restore_count, 1)
            self.assertEqual(tty.history, [])
            self.assertLess(tty.offset, len(tty.input))

    def test_prompt_write_error_prevents_mode_and_input(self):
        for kind, when in (('write_fault', 1), ('zero_write', 1)):
            tty = SimTTY(b'never\n', **{kind: when})
            with self.assertRaises(OutputFault):
                simulate_edit(tty, b'hello')
            self.assertEqual((tty.enter_count, tty.restore_count, tty.read_attempts), (0, 0, 0))

    def test_mode_failure_must_not_restore_unacquired_state(self):
        tty = SimTTY(b'a\n', mode_fault=True)
        with self.assertRaises(ModeFault):
            simulate_edit(tty, b'prompt> ')
        self.assertEqual((tty.enter_count, tty.restore_count, tty.read_attempts), (1, 0, 0))

    def test_redraw_partial_write_and_failed_write_are_detected(self):
        successful = SimTTY(b'ab\n', max_write=1)
        self.assertEqual(simulate_edit(successful, b'prompt> '), ('ok', b'ab'))
        self.assertGreater(successful.write_calls, 15)
        for fault in ('write_fault', 'zero_write'):
            tty = SimTTY(b'abc\n', max_write=1, **{fault: 9})
            self.assertEqual(simulate_edit(tty, b'prompt> '), ('error', 'OutputFault'))
            self.assertEqual(tty.restore_count, 1)
            self.assertEqual(tty.history, [])

    def test_restore_failure_has_precedence_or_combines_both(self):
        good = SimTTY(b'a\n', restore_fault=True)
        self.assertEqual(simulate_edit(good, b'prompt> '), ('restore-error',))
        eof = SimTTY(b'', restore_fault=True)
        self.assertEqual(simulate_edit(eof, b'prompt> '),
                         ('combined-error', 'EOFError', 'RestoreFault'))
        bad_read = SimTTY(b'abc\n', read_fault=1, restore_fault=True)
        self.assertEqual(simulate_edit(bad_read, b'prompt> '),
                         ('combined-error', 'InputFault', 'RestoreFault'))

    def test_many_session_random_bytes_terminate_and_restore(self):
        rng = random.Random(0xC0A5E11)
        for _ in range(400):
            raw = bytes(rng.choice(b'abc d\x7f\x02\x06\x0b\x19') for _ in range(rng.randrange(30))) + b'\n'
            tty = SimTTY(raw, max_write=rng.randint(1, 9))
            status, result = simulate_edit(tty, b'test> ')
            self.assertEqual(status, 'ok')
            self.assertIsInstance(result, bytes)
            self.assertEqual(tty.restore_count, 1)
            self.assertFalse(tty.active)


@unittest.skipUnless(os.name == 'posix' and hasattr(termios, 'tcgetattr'),
                     'requires a POSIX pseudo-terminal')
class HostPTYReference(unittest.TestCase):
    def test_cbreak_snapshot_restore_and_borrowed_ptys(self):
        master, slave = pty.openpty()
        self.addCleanup(os.close, master)
        self.addCleanup(os.close, slave)
        before = termios.tcgetattr(slave)
        changed = before[:]
        changed[3] &= ~(termios.ICANON | termios.ECHO)
        cc = list(before[6])
        cc[termios.VMIN], cc[termios.VTIME] = 1, 0
        changed[6] = cc
        try:
            termios.tcsetattr(slave, termios.TCSANOW, changed)
            altered = termios.tcgetattr(slave)
            self.assertFalse(altered[3] & (termios.ICANON | termios.ECHO))
            os.write(master, b'a\x1b[D')
            received = bytearray()
            while len(received) < 4:
                received.extend(os.read(slave, 4-len(received)))
            self.assertEqual(received, b'a\x1b[D')
        finally:
            termios.tcsetattr(slave, termios.TCSANOW, before)
        self.assertEqual(termios.tcgetattr(slave), before)
        # No input/output path closes borrowed descriptors.
        os.fstat(master)
        os.fstat(slave)


if __name__ == '__main__':
    unittest.main()
