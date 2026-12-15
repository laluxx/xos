"""Single-owner streaming build tree, bounded parallel subprocesses, complete logs."""
import codecs
import os
import re
import selectors
import shlex
import shutil
import signal
import subprocess
import sys
import time
from collections import deque
from dataclasses import dataclass
from pathlib import Path

from .ui import capabilities, terminal_session
from .profiling import record_job
from .nix_events import NixEvents


@dataclass(frozen=True)
class Job:
    label: str
    command: list
    path: Path
    cwd: Path | None = None
    env: dict | None = None


# Child control sequences must never reposition or corrupt the parent terminal.
ESCAPES = re.compile(r'\x1b(?:\[[0-?]*[ -/]*[@-~]|\][^\x07\x1b]*(?:\x07|\x1b\\)|[ -/]*[@-Z\\-_])')


def safe_text(line):
    return ''.join(c for c in ESCAPES.sub('', line) if c == '\t' or (ord(c) >= 32 and not 127 <= ord(c) <= 159)).expandtabs(4)


class Reporter:
    def __init__(self, total, workers):
        self.total, self.workers = total, workers
        self.caps = capabilities()
        self.rows = 0
        self.start = time.monotonic()
        self.done = self.failed = 0
        self.active = {}
        self.progress = {}
        self.frame = 0
        self.last_draw = 0
        self.nix = {}
        self.copy_notices = {}
        self.last_output = {}
        self.last_heartbeat = {}
        self.heartbeat_seconds = max(.1, float(os.environ.get("XOS_HEARTBEAT_SECONDS", "15")))
        self.verbosity = os.environ.get('XOS_VERBOSE', '1')
        self.quiet = self.verbosity == '0'

    def paint(self, text, color):
        palette = {'31': '38;2;255;129;151', '32': '38;2;131;245;193', '33': '38;2;246;207;131', '36': '38;2;155;170;255', '1;36': '1;38;2;131;245;193'}
        return f'\x1b[{palette.get(color, color)}m{text}\x1b[0m' if self.caps.color else text

    def clear(self):
        if self.rows:
            sys.stdout.write(f'\x1b[{self.rows}A' + '\r\x1b[J')
            self.rows = 0

    def write(self, text):
        self.clear()
        print(text, flush=True)

    def draw(self):
        now = time.monotonic()
        if not self.caps.animation:
            for label, (start, detail) in self.active.items():
                last = self.last_output.get(label, start)
                if (label in self.nix or now-last >= self.heartbeat_seconds) and now-self.last_heartbeat.get(label, start) >= self.heartbeat_seconds:
                    self.last_heartbeat[label] = now
                    summary = self.nix[label].summary() if label in self.nix else ''
                    count = self.copy_notices.get(label, 0)
                    if count: summary = ' · '.join(filter(None, (summary, f'{count} source-copy notices')))
                    activity = f'no output for {now-last:.1f}s' if now-last >= self.heartbeat_seconds else 'receiving events'
                    self.write(f'  WAIT / {label} / {now-start:.1f}s elapsed / {activity} / process pending {summary}')
            return
        if not self.active or now - self.last_draw < .10:
            return
        self.last_draw = time.monotonic()
        self.clear()
        size = shutil.get_terminal_size((80, 24))
        width = max(1, size.columns - 1)
        limit = max(0, min(8, size.lines - 3))
        elapsed = time.monotonic()-self.start
        count = self.done + self.failed
        bar = '━' * (12*count//self.total) + '─' * (12-12*count//self.total)
        lines = [(f'  XOS  [{bar}] {count}/{self.total} jobs  {len(self.active)}/{self.workers} active  {self.failed} failed  {elapsed:.1f}s', '1;36')]
        for label, (start, detail) in list(self.active.items())[:limit]:
            spin = '⠋⠙⠹⠸⠼⠴⠦⠧⠇⠏'[self.frame % 10]
            step = self.progress.get(label)
            progress = f' [{step[0]}/{step[1]}]' if step else ''
            silent = now-self.last_output.get(label, start)
            note = f' · silent {silent:.0f}s' if silent >= self.heartbeat_seconds else ''
            events = self.nix.get(label)
            summary = events.summary() if events else ''
            count = self.copy_notices.get(label, 0)
            if count: summary = ' · '.join(filter(None, (summary, f'{count} source-copy notices')))
            lines.append((f'  ├─ {spin} {label}{progress}  {now-start:.1f}s{note}  {summary or detail}', '33' if note else '36'))
            if events:
                for item in events.rows()[:max(0, limit-len(lines)+1)]:
                    lines.append((f'  │  └─ {spin} {item}', '36'))
        if len(self.active)>limit and size.lines>3:
            lines.append((f'  └─ +{len(self.active)-limit} more active', '2'))
        for line,color in lines:
            # Keep the live tree to one physical row per entry, including wide glyphs.
            from unicodedata import east_asian_width, combining
            clipped, used = '', 0
            for char in safe_text(line):
                step = 0 if combining(char) else 2 if east_asian_width(char) in ('W','F') else 1
                if used + step > width: break
                clipped += char
                used += step
            print(self.paint(clipped, color))
        sys.stdout.flush()
        self.rows = len(lines)
        self.frame += 1

    def lines(self, label, lines):
        output = []
        prefix = self.paint('│ ' + label, '36')
        for raw in lines:
            if label in self.nix:
                raw = self.nix[label].feed(raw)
                if raw is None:
                    continue
            line = safe_text(raw)
            if not line.strip():
                continue
            if label in self.active:
                self.active[label] = (self.active[label][0], line)
            match = re.match(r'^\s*\[(\d+)/(\d+)\]', line)
            if match:
                done, total = map(int, match.groups())
                if 0 <= done <= total and total:
                    self.progress[label] = (done, total)
            lower = line.lower()
            # Routine source-copy notices swamp captured builds. Count notices,
            # not bytes or completed paths; preserve every original byte on disk.
            # Never suppress warnings, errors, or full verbosity.
            if (self.verbosity == '1' and label in self.nix and
                    re.fullmatch(r"copying '/nix/store/[^']+' to the store", line)):
                count = self.copy_notices.get(label, 0) + 1
                self.copy_notices[label] = count
                if count % 64 == 0 and not self.caps.animation:
                    output.append(f'  {prefix} {self.paint(str(count) + " source-copy notices · raw log retained", "2")}')
                continue
            color = '31' if re.search(r'\b(error|failed|fatal)\b', lower) else '33' if 'warning' in lower else '32' if re.search(r'\b(ok|passed|finished)\b', lower) else '2'
            if color in ('31','33') or (not self.quiet and (not self.caps.animation or self.verbosity == '2')):
                output.append(f'  {prefix} {self.paint(line, color)}')
        if output:
            self.write('\n'.join(output))

    def line(self, label, line):
        self.lines(label, [line])


def _open_log(path):
    path.parent.mkdir(parents=True, exist_ok=True)
    try:
        return path, path.open('xb')
    except FileExistsError:
        path = path.with_name(f'{path.stem}-{os.getpid()}-{time.time_ns()}{path.suffix}')
        return path, path.open('xb')


def _stop(process):
    try: os.killpg(process.pid, signal.SIGINT)
    except ProcessLookupError: pass


def run_batch(jobs, workers=1):
    jobs = list(jobs)
    if not jobs: return 0
    if workers < 1 or len({job.label for job in jobs}) != len(jobs):
        raise ValueError('batch needs positive workers and unique labels')
    workers = min(workers, len(jobs))
    reporter = Reporter(len(jobs), workers)
    waiting, active, codes = deque(enumerate(jobs)), {}, {}
    reporter.write(reporter.paint(f'XOS / BUILD TREE  ·  {len(jobs)} job(s)  ·  {workers} worker(s)', '1;36'))
    from contextlib import nullcontext
    with selectors.DefaultSelector() as selector, (terminal_session() if reporter.caps.animation else nullcontext()):
        try:
            while waiting or active:
                while waiting and len(active) < workers:
                    index, job = waiting.popleft()
                    path, log = _open_log(job.path)
                    reporter.write(f'  {reporter.paint("START", "36")} {job.label}\n    $ {safe_text(shlex.join(map(str, job.command)))}\n    Log: {path}')
                    start = time.monotonic()
                    try:
                        process = subprocess.Popen(job.command, cwd=job.cwd, env=job.env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, start_new_session=True, bufsize=0)
                    except OSError as error:
                        log.write(str(error).encode()); log.close()
                        record_job(path, job.label, start, 127)
                        reporter.write(reporter.paint(f'  FAIL {job.label}: {error}', '31')); codes[index]=127; reporter.failed+=1
                        continue
                    active[process.pid] = [index, job, process, log, codecs.getincrementaldecoder('utf-8')('replace'), '', start, path]
                    selector.register(process.stdout, selectors.EVENT_READ, process.pid)
                    reporter.active[job.label] = (time.monotonic(), 'starting')
                    if 'internal-json' in job.command:
                        reporter.nix[job.label] = NixEvents()
                reporter.draw()
                for key, _ in selector.select(.05 if active else 0):
                    entry = active[key.data]
                    index, job, process, log, decoder, pending, start, path = entry
                    data = os.read(key.fd, 65536)
                    if data:
                        log.write(data); log.flush()
                        reporter.last_output[job.label] = time.monotonic()
                        chunks = re.split(r'[\r\n]', pending + decoder.decode(data))
                        entry[5] = chunks.pop()
                        reporter.lines(job.label, chunks)
                        # Bound display buffering for a child that never emits a newline.
                        if len(entry[5]) > 65536:
                            reporter.line(job.label, entry[5][:65536]); entry[5] = entry[5][65536:]
                    else:
                        selector.unregister(key.fileobj); key.fileobj.close()
                        reporter.line(job.label, pending + decoder.decode(b'', final=True))
                        entry[5] = ''
                for pid, entry in list(active.items()):
                    index, job, process, log, decoder, pending, start, path = entry
                    code = process.poll()
                    if code is None or not process.stdout.closed: continue
                    log.close(); del active[pid]; del reporter.active[job.label]
                    reporter.progress.pop(job.label, None)
                    events = reporter.nix.pop(job.label, None)
                    copies = reporter.copy_notices.pop(job.label, 0)
                    if copies:
                        reporter.write(f'  {reporter.paint("│ " + job.label, "36")} {copies} source-copy notices · raw log retained')
                    reporter.last_output.pop(job.label, None)
                    reporter.last_heartbeat.pop(job.label, None)
                    codes[index] = code if code >= 0 else 128-code
                    record_job(path, job.label, start, codes[index], events.timings() if events is not None else None)
                    if code: reporter.failed += 1
                    else: reporter.done += 1
                    reporter.write(reporter.paint(f'  {"FAIL" if code else "DONE"} / {job.label} / {time.monotonic()-start:.2f}s' + (f' / exit {codes[index]} / {path}' if code else ''), '31' if code else '32'))
                    if code and (reporter.quiet or (reporter.caps.animation and reporter.verbosity != '2')):
                        with path.open('rb') as tail:
                            tail.seek(max(0,path.stat().st_size-16384))
                            for line in tail.read().decode(errors='replace').splitlines()[-24:]:
                                reporter.write(safe_text(line))
        finally:
            reporter.clear()
            for entry in active.values(): _stop(entry[2])
            deadline = time.monotonic()+3
            for entry in active.values():
                process = entry[2]
                try: process.wait(timeout=max(0,deadline-time.monotonic()))
                except subprocess.TimeoutExpired:
                    try: os.killpg(process.pid,signal.SIGKILL)
                    except ProcessLookupError: pass
                    process.wait()
                if process.stdout: process.stdout.close()
                entry[3].close()
                code = process.returncode
                events = reporter.nix.get(entry[1].label)
                record_job(entry[7], entry[1].label, entry[6], code if code >= 0 else 128-code, events.timings() if events is not None else None)
    reporter.write(reporter.paint(f'XOS / {reporter.done} completed · {reporter.failed} failed · {time.monotonic()-reporter.start:.2f}s', '31' if reporter.failed else '32'))
    return next((codes[i] for i in sorted(codes) if codes[i]), 0)


def run_logged(command, label, path, cwd=None, env=None):
    return run_batch([Job(label, command, path, cwd, env)])
