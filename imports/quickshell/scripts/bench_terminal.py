#!/usr/bin/env python3
"""Compare cached projection with the previous full-row policy, without a PTY."""
from collections import deque, namedtuple
from statistics import median
from time import perf_counter
from types import SimpleNamespace
from terminal_frame import Frames, project_row, transcript

Cell = namedtuple('Cell', 'data fg bg bold italics underscore strikethrough reverse', defaults=(' ', 'default', 'default', False, False, False, False, False))
COLS, ROWS, SAMPLES = 120, 40, 200


def measure(cached):
    default = Cell()
    s = SimpleNamespace(history=SimpleNamespace(top=deque(maxlen=5000)),
                        buffer=[{x: Cell(chr(97 + x % 26)) for x in range(COLS)} for _ in range(ROWS)],
                        cursor=SimpleNamespace(x=0, y=0, hidden=False), default_char=default)
    frames = Frames(); old = None; changes = 0
    start = perf_counter()
    for index in range(SAMPLES):
        s.buffer[index % ROWS][index % COLS] = Cell(str(index % 10), bold=(index // 120) % 2 == 0)
        if cached:
            changes += len(frames.frame(s, COLS, ROWS)['changes'])
        else:
            new = [project_row(line, COLS, default) for line in s.buffer]
            changes += sum(old is None or row != old[i] for i,row in enumerate(new))
            old = new
    return (perf_counter()-start)*1000, changes


def main():
    samples = {False: [], True: []}
    for index in range(7):
        for mode in (False, True) if index % 2 == 0 else (True, False):
            ms, count = measure(mode)
            samples[mode].append(ms)
            assert count == 239, count
    for mode, label in ((False,'Full projection'), (True,'Cached projection')):
        print(f'{label}: {SAMPLES} frames, median {median(samples[mode]):.2f} ms, 239 changed rows')
    default = Cell(); row = {i: Cell('x') for i in range(COLS)}
    screen = SimpleNamespace(history=SimpleNamespace(top=deque([row]*5000,maxlen=5000)),buffer=[row]*ROWS, default_char=default)
    times=[]
    for _ in range(7):
        start=perf_counter(); result=transcript(screen,COLS,ROWS);times.append((perf_counter()-start)*1000)
    print(f'Snapshot: {len(result["text"])} UTF-16 units, median {median(times):.2f} ms, truncated={result["truncated"]}')


if __name__ == '__main__': main()
