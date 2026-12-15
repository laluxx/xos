"""Isolated PTY benchmarks for the Monad interactive TUI."""

from __future__ import annotations

import argparse
import json
import math
import os
from pathlib import Path
import re
import select
import signal
import statistics
import struct
import subprocess
import sys
import tempfile
import time
import unicodedata

try:
    import fcntl
    import pty
    import termios
except ImportError:  # pragma: no cover - only unavailable on non-POSIX hosts
    fcntl = None
    pty = None
    termios = None


ROOT = Path(__file__).resolve().parents[2]
READ_LIMIT = 65536
TRANSCRIPT_LIMIT = 1024 * 1024
STARTUP_MARKERS = (b"v18.13.3", " 1".encode())
STARTUP_TIMEOUT = 20.0
ERROR_PREFIX = "Monad TUI benchmark:"
SPINNER_FRAMES = ("⠋", "⠙", "⠹", "⠸", "⠼", "⠴", "⠦", "⠧", "⠇", "⠏")
ANSI_RE = re.compile(
    rb"\x1b\[[0-?]*[ -/]*[@-~]|\x1b\][^\x07]*(?:\x07|\x1b\\)"
)


def _terminal_text(value: bytes) -> bytes:
    return ANSI_RE.sub(b"", value).replace(b"\r", b"")


class TerminalScreen:
    """Small PTY screen model for assertions against incremental cell updates."""

    def __init__(self, rows: int, columns: int):
        self.rows = rows
        self.columns = columns
        self.cells = [[" " for _ in range(columns)] for _ in range(rows)]
        self.row = 0
        self.column = 0
        self.pending = b""

    def resize(self, rows: int, columns: int) -> None:
        self.rows = rows
        self.columns = columns
        self.cells = [[" " for _ in range(columns)] for _ in range(rows)]
        self.row = 0
        self.column = 0
        self.pending = b""

    def contains(self, marker: str) -> bool:
        return marker in "\n".join("".join(row) for row in self.cells)

    def status_line(self) -> str:
        return "".join(self.cells[-1])

    def _linefeed(self) -> None:
        self.row += 1
        if self.row >= self.rows:
            self.cells.pop(0)
            self.cells.append([" " for _ in range(self.columns)])
            self.row = self.rows - 1

    def _put(self, character: str) -> None:
        if unicodedata.combining(character):
            if self.column > 0:
                self.cells[self.row][self.column - 1] += character
            return
        if self.column >= self.columns:
            self._linefeed()
            self.column = 0
        width = (
            2
            if unicodedata.east_asian_width(character) in {"W", "F"}
            else 1
        )
        if width == 2 and self.column + 1 >= self.columns:
            self._linefeed()
            self.column = 0
        self.cells[self.row][self.column] = character
        if width == 2:
            self.cells[self.row][self.column + 1] = ""
        self.column += width

    def _handle_csi(self, parameters: bytes, final: int) -> None:
        text = parameters.decode("ascii", "ignore")
        if final in (ord("H"), ord("f")):
            parts = text.split(";")
            row = int(parts[0]) if parts and parts[0].isdigit() else 1
            column = int(parts[1]) if len(parts) > 1 and parts[1].isdigit() else 1
            self.row = min(self.rows - 1, max(0, row - 1))
            self.column = min(self.columns - 1, max(0, column - 1))
        elif final == ord("J") and text in {"2", "3"}:
            self.cells = [[" " for _ in range(self.columns)]
                          for _ in range(self.rows)]
        elif final == ord("K"):
            for column in range(self.column, self.columns):
                self.cells[self.row][column] = " "

    def feed(self, chunk: bytes) -> None:
        data = self.pending + chunk
        offset = 0
        while offset < len(data):
            value = data[offset]
            if value == 0x1B:
                if offset + 1 >= len(data):
                    break
                if data[offset + 1] == ord("["):
                    end = offset + 2
                    while end < len(data) and not 0x40 <= data[end] <= 0x7E:
                        end += 1
                    if end == len(data):
                        break
                    self._handle_csi(data[offset + 2:end], data[end])
                    offset = end + 1
                    continue
                if data[offset + 1] == ord("]"):
                    end = offset + 2
                    while end < len(data):
                        if data[end] == 0x07:
                            end += 1
                            break
                        if data[end:end + 2] == b"\x1b\\":
                            end += 2
                            break
                        end += 1
                    if end == len(data) and data[-1] not in (0x07, 0x5C):
                        break
                    offset = end
                    continue
                offset += 2
                continue
            if value == 0x0D:
                self.column = 0
                offset += 1
                continue
            if value == 0x0A:
                self._linefeed()
                offset += 1
                continue
            if value < 0x20 or value == 0x7F:
                offset += 1
                continue
            if value < 0x80:
                self._put(chr(value))
                offset += 1
                continue
            width = 2 if value < 0xE0 else 3 if value < 0xF0 else 4
            if offset + width > len(data):
                break
            try:
                character = data[offset:offset + width].decode("utf-8")
            except UnicodeDecodeError:
                character = "\ufffd"
                width = 1
            self._put(character)
            offset += width
        self.pending = data[offset:]


class BenchmarkError(RuntimeError):
    """A TUI benchmark could not complete its measured operation."""


class PtyChild:
    def __init__(self, pid: int):
        self.pid = pid
        self.returncode: int | None = None

    def poll(self) -> int | None:
        if self.returncode is not None:
            return self.returncode
        try:
            waited, status = os.waitpid(self.pid, os.WNOHANG)
        except InterruptedError:
            return None
        if waited == self.pid:
            self.returncode = os.waitstatus_to_exitcode(status)
        return self.returncode

    def wait(self, timeout: float | None = None) -> int:
        deadline = None if timeout is None else time.monotonic() + timeout
        while self.poll() is None:
            if deadline is not None and time.monotonic() >= deadline:
                raise subprocess.TimeoutExpired("monad tui", timeout)
            time.sleep(0.01)
        return self.returncode

    def kill(self) -> None:
        if self.poll() is None:
            try:
                os.kill(self.pid, signal.SIGKILL)
            except ProcessLookupError:
                pass


def _read_until(
    master: int,
    process: PtyChild,
    transcript: bytearray,
    marker: bytes,
    timeout: float,
    raw: bool = False,
    screen: TerminalScreen | None = None,
) -> None:
    deadline = time.monotonic() + timeout
    normalized_marker = marker if raw else _terminal_text(marker)
    screen_marker = None if raw or screen is None else normalized_marker.decode(
        "utf-8", "replace"
    )
    while time.monotonic() < deadline:
        latest = transcript[-TRANSCRIPT_LIMIT:]
        observed = latest if raw else _terminal_text(latest)
        if normalized_marker in observed or (
            screen_marker is not None and screen.contains(screen_marker)
        ):
            return
        if process.poll() is not None:
            raise BenchmarkError(
                f"monad tui exited with status {process.returncode} before "
                f"emitting {marker!r}"
            )
        readable, _, _ = select.select([master], [], [], 0.05)
        if not readable:
            continue
        try:
            chunk = os.read(master, READ_LIMIT)
        except OSError:
            break
        if not chunk:
            break
        transcript.extend(chunk)
        if screen is not None:
            screen.feed(chunk)
        if len(transcript) > TRANSCRIPT_LIMIT * 2:
            del transcript[:-TRANSCRIPT_LIMIT]
    tail = bytes(transcript[-4096:]) if raw else _terminal_text(
        bytes(transcript[-4096:])
    )
    raise BenchmarkError(
        f"timed out waiting for TUI output {marker!r}; transcript tail={tail!r}"
    )


def _wait_until_worker_idle(
    master: int,
    process: PtyChild,
    transcript: bytearray,
    screen: TerminalScreen,
    timeout: float,
) -> int:
    started = time.perf_counter_ns()
    deadline = time.monotonic() + timeout
    while any(frame in screen.status_line() for frame in SPINNER_FRAMES):
        if process.poll() is not None:
            raise BenchmarkError(
                f"monad tui exited with status {process.returncode} "
                "during worker initialization"
            )
        remaining = deadline - time.monotonic()
        if remaining <= 0:
            raise BenchmarkError("timed out waiting for the REPL worker to initialize")
        readable, _, _ = select.select([master], [], [], min(0.05, remaining))
        if not readable:
            continue
        try:
            chunk = os.read(master, READ_LIMIT)
        except OSError as error:
            raise BenchmarkError(f"cannot read TUI terminal: {error}") from error
        if not chunk:
            continue
        transcript.extend(chunk)
        screen.feed(chunk)
        if len(transcript) > TRANSCRIPT_LIMIT * 2:
            del transcript[:-TRANSCRIPT_LIMIT]
    return time.perf_counter_ns() - started


def _send(master: int, data: bytes) -> None:
    try:
        os.write(master, data)
    except OSError as error:
        raise BenchmarkError(f"cannot write to TUI terminal: {error}") from error


def _collect_for(
    master: int,
    process: PtyChild,
    duration: float,
    transcript: bytearray | None = None,
    screen: TerminalScreen | None = None,
) -> tuple[int, int]:
    started = time.perf_counter_ns()
    deadline = time.monotonic() + duration
    byte_count = 0
    while time.monotonic() < deadline:
        if process.poll() is not None:
            raise BenchmarkError(
                f"monad tui exited with status {process.returncode} "
                "during a measured interval"
            )
        readable, _, _ = select.select([master], [], [],
                                       max(0.0, min(
                                           0.05, deadline - time.monotonic()
                                       )))
        if not readable:
            continue
        try:
            chunk = os.read(master, READ_LIMIT)
        except OSError as error:
            raise BenchmarkError(f"cannot read TUI terminal: {error}") from error
        if not chunk:
            continue
        byte_count += len(chunk)
        if screen is not None:
            screen.feed(chunk)
        if transcript is not None:
            transcript.extend(chunk)
            if len(transcript) > TRANSCRIPT_LIMIT * 2:
                del transcript[:-TRANSCRIPT_LIMIT]
    elapsed_ns = time.perf_counter_ns() - started
    return byte_count, elapsed_ns


def _measure_expression(
    master: int,
    process: PtyChild,
    transcript: bytearray,
    source: bytes,
    result: bytes,
    timeout: float,
    screen: TerminalScreen,
) -> int:
    transcript.clear()
    started = time.perf_counter_ns()
    _send(master, source + b"\n")
    _read_until(master, process, transcript, result, timeout, screen=screen)
    return time.perf_counter_ns() - started


def _run_session(binary: Path, timeout: float) -> dict[str, tuple[int, str]]:
    with tempfile.TemporaryDirectory(prefix="monad-tui-benchmark-") as home:
        environment = os.environ.copy()
        environment["HOME"] = home
        environment["TERM"] = "xterm-256color"
        environment["MONAD_TUI_NERD_ICONS"] = "1"
        environment.pop("MONAD_NO_PROMPT", None)
        environment.pop("INSIDE_EMACS", None)
        try:
            pid, master = pty.fork()
        except OSError as error:
            raise BenchmarkError(f"cannot start {binary} tui: {error}") from error
        if pid == 0:
            try:
                os.chdir(ROOT)
                os.execve(str(binary), [str(binary), "tui"], environment)
            except OSError as error:
                os.write(2, f"cannot exec {binary} tui: {error}\n".encode())
                os._exit(127)
        process = PtyChild(pid)
        fcntl_set_size(master)

        transcript = bytearray()
        screen = TerminalScreen(rows=24, columns=120)
        started = time.perf_counter_ns()
        try:
            for marker in STARTUP_MARKERS:
                _read_until(master, process, transcript, marker, timeout,
                            screen=screen)
            startup_ns = time.perf_counter_ns() - started
            ready_ns = _wait_until_worker_idle(
                master, process, transcript, screen, timeout
            )
            measurements: dict[str, tuple[int, str]] = {
                "dashboard_startup": (startup_ns, "ns"),
                "worker_ready_latency": (ready_ns, "ns"),
            }

            measurements["first_expression_roundtrip"] = (
                _measure_expression(master, process, transcript,
                                    b"id (700 + 9)", b"709", timeout, screen),
                "ns",
            )
            measurements["warm_expression_roundtrip"] = (
                _measure_expression(master, process, transcript,
                                    b"id (701 + 9)", b"710", timeout, screen),
                "ns",
            )

            transcript.clear()
            started = time.perf_counter_ns()
            _send(master, b"draft_probe")
            _read_until(master, process, transcript, b"draft_probe", timeout,
                        screen=screen)
            measurements["input_redraw_latency"] = (
                time.perf_counter_ns() - started, "ns"
            )
            _send(master, b"\x03")

            transcript.clear()
            started = time.perf_counter_ns()
            _send(master, b"\x1b[<0;120;24M")
            _read_until(master, process, transcript, b"REPL settings", timeout,
                        screen=screen)
            measurements["settings_popup_latency"] = (
                time.perf_counter_ns() - started, "ns"
            )
            _send(master, b"\x1b[<0;120;24M")

            transcript.clear()
            started = time.perf_counter_ns()
            screen.resize(rows=30, columns=100)
            fcntl_set_size(master, rows=30, columns=100)
            _read_until(master, process, transcript, b"\x1b[2J", timeout,
                        raw=True, screen=screen)
            measurements["resize_full_redraw_latency"] = (
                time.perf_counter_ns() - started, "ns"
            )

            transcript.clear()
            _send(master, b"show {1..}\n")
            _read_until(master, process, transcript, "⠋".encode(), timeout,
                        screen=screen)
            transcript.clear()
            rendered_bytes, elapsed_ns = _collect_for(
                master, process, 0.25, transcript, screen
            )
            if rendered_bytes == 0:
                raise BenchmarkError("stream produced no terminal render bytes")
            measurements["stream_terminal_bytes_per_second"] = (
                int(rendered_bytes * 1_000_000_000 / elapsed_ns), "bytes/s"
            )

            transcript.clear()
            started = time.perf_counter_ns()
            _send(master, b"id (987654320 + 1)\n")
            _read_until(master, process, transcript, b"queued 1", timeout,
                        screen=screen)
            measurements["queued_input_visibility_latency"] = (
                time.perf_counter_ns() - started, "ns"
            )

            transcript.clear()
            started = time.perf_counter_ns()
            _send(master, b"\x03")
            _read_until(master, process, transcript, b"987_654_321", timeout,
                        screen=screen)
            measurements["cancel_to_queued_result_latency"] = (
                time.perf_counter_ns() - started, "ns"
            )
            return measurements
        finally:
            if process.poll() is None:
                try:
                    _send(master, b"\x04")
                    process.wait(timeout=2)
                except (BenchmarkError, subprocess.TimeoutExpired):
                    process.kill()
                    process.wait()
            os.close(master)


def fcntl_set_size(fd: int, rows: int = 24, columns: int = 120) -> None:
    if fcntl is None or termios is None:
        raise BenchmarkError("PTY benchmarks require a POSIX terminal")
    fcntl.ioctl(fd, termios.TIOCSWINSZ,
                struct.pack("HHHH", rows, columns, 0, 0))


def _summary(values: list[int], unit: str) -> dict[str, int | float | str]:
    ordered = sorted(values)
    median = statistics.median(values)
    deviations = [abs(value - median) for value in values]
    p95_index = max(0, math.ceil(len(ordered) * 0.95) - 1)
    suffix = "ns" if unit == "ns" else "bytes_per_second"
    return {
        "unit": unit,
        f"median_{suffix}": int(median),
        f"mad_{suffix}": int(statistics.median(deviations)),
        f"p95_{suffix}": ordered[p95_index],
        f"min_{suffix}": ordered[0],
        f"max_{suffix}": ordered[-1],
    }


def _print_summary(name: str, summary: dict[str, int | float | str]) -> None:
    if summary["unit"] == "ns":
        print(
            f"{name:40} median "
            f"{summary['median_ns'] / 1_000_000:8.2f} ms  "
            f"MAD {summary['mad_ns'] / 1_000_000:7.2f} ms  "
            f"p95 {summary['p95_ns'] / 1_000_000:8.2f} ms"
        )
    else:
        print(
            f"{name:40} median "
            f"{summary['median_bytes_per_second'] / 1024:8.2f} KiB/s  "
            f"MAD {summary['mad_bytes_per_second'] / 1024:7.2f} KiB/s  "
            f"p95 {summary['p95_bytes_per_second'] / 1024:8.2f} KiB/s"
        )


def _parse_args(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(
        prog="./make benchmark tui",
        description="Measure only the Monad interactive TUI through a real PTY.",
        allow_abbrev=False,
    )
    parser.add_argument("--repeat", type=int, default=5,
                        help="measured sessions per case (default: 5)")
    parser.add_argument("--warmup", type=int, default=1,
                        help="discarded sessions per case (default: 1)")
    parser.add_argument("--timeout", type=float, default=STARTUP_TIMEOUT,
                        help="per-interaction timeout in seconds (default: 20)")
    parser.add_argument("--json", metavar="PATH",
                        help="write the TUI-only measurements as JSON")
    return parser.parse_args(argv)


def main(argv: list[str] | None = None) -> int:
    args = _parse_args(sys.argv[1:] if argv is None else argv)
    if pty is None:
        raise BenchmarkError("PTY benchmarks require a POSIX terminal")
    if args.repeat <= 0:
        raise BenchmarkError("--repeat must be positive")
    if args.warmup < 0:
        raise BenchmarkError("--warmup cannot be negative")
    if not math.isfinite(args.timeout) or args.timeout <= 0:
        raise BenchmarkError("--timeout must be a finite positive number")

    binary_value = os.environ.get("MONAD_BINARY")
    if not binary_value:
        raise BenchmarkError("MONAD_BINARY is unset; invoke through ./make")
    binary = Path(binary_value).expanduser().resolve()
    if not binary.is_file():
        raise BenchmarkError(f"Monad executable does not exist: {binary}")

    cases: tuple[tuple[str, str], ...] = (
        ("dashboard_startup", "ns"),
        ("worker_ready_latency", "ns"),
        ("first_expression_roundtrip", "ns"),
        ("warm_expression_roundtrip", "ns"),
        ("input_redraw_latency", "ns"),
        ("settings_popup_latency", "ns"),
        ("resize_full_redraw_latency", "ns"),
        ("stream_terminal_bytes_per_second", "bytes/s"),
        ("queued_input_visibility_latency", "ns"),
        ("cancel_to_queued_result_latency", "ns"),
    )
    print("Monad TUI-only benchmark")
    print(f"binary: {binary}")
    print(f"repeat: {args.repeat}  warmup: {args.warmup}  timeout: {args.timeout:g}s")
    print("terminal: xterm-256color (120x24 PTY; resize case uses 100x30)")
    print("build time is excluded; each session invokes `monad tui` once.")
    print("stream throughput counts terminal-render bytes, not language values.")

    samples_by_case: dict[str, list[int]] = {}
    units_by_case = dict(cases)
    for name, _unit in cases:
        samples_by_case[name] = []

    print("\nWarming up complete TUI sessions", flush=True)
    for _ in range(args.warmup):
        _run_session(binary, args.timeout)
    for index in range(args.repeat):
        print(f"\nMeasured TUI session {index + 1}/{args.repeat}", flush=True)
        measurements = _run_session(binary, args.timeout)
        for name, _unit in cases:
            value, measured_unit = measurements[name]
            if measured_unit != units_by_case[name]:
                raise BenchmarkError(
                    f"benchmark case {name!r} reported {measured_unit!r}, "
                    f"expected {units_by_case[name]!r}"
                )
            samples_by_case[name].append(value)
            if measured_unit == "ns":
                print(f"  {name}: {value / 1_000_000:.2f} ms", flush=True)
            else:
                print(f"  {name}: {value / 1024:.2f} KiB/s", flush=True)

    results: dict[str, dict[str, int | float | str]] = {}
    print("\nTUI benchmark summaries")
    for name, unit in cases:
        results[name] = _summary(samples_by_case[name], unit)
        _print_summary(name, results[name])

    report = {
        "schema_version": 2,
        "benchmark": "monad-tui",
        "binary": str(binary),
        "build_mode": os.environ.get("MONAD_TUI_BENCH_BUILD_MODE", "existing"),
        "terminal": {
            "type": "xterm-256color",
            "initial": {"columns": 120, "rows": 24},
            "resize": {"columns": 100, "rows": 30},
        },
        "repeat": args.repeat,
        "warmup": args.warmup,
        "measurements": {
            name: {**summary, "samples": samples_by_case[name]}
            for name, summary in results.items()
        },
    }
    if args.json:
        destination = Path(args.json).expanduser()
        if not destination.is_absolute():
            destination = ROOT / destination
        destination.parent.mkdir(parents=True, exist_ok=True)
        destination.write_text(json.dumps(report, indent=2) + "\n",
                               encoding="utf-8")
        print(f"\nJSON: {destination}")
    return 0


if __name__ == "__main__":
    try:
        raise SystemExit(main())
    except BenchmarkError as error:
        print(f"{ERROR_PREFIX} {error}", file=sys.stderr)
        raise SystemExit(2)
    except BrokenPipeError:
        raise SystemExit(0)
