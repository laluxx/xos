"""Pure terminal cell projection and incremental publication.

Coordinates are terminal cells, not Unicode code points. Empty data marks a
wide-character continuation; it consumes one column without drawing text.
The consumer may replace individual rows without rebuilding the screen.
"""
import re
from collections import deque
from itertools import chain, islice

MAX_TRANSCRIPT_UNITS = 262144
PALETTE = dict(zip(('black','red','green','brown','blue','magenta','cyan','white',
                    'brightblack','brightred','brightgreen','brightbrown','brightblue',
                    'brightmagenta','brightcyan','brightwhite'),
                   ('#242429','#e06c75','#98c379','#e5c07b','#61afef','#c678dd','#56b6c2','#d0d0d8',
                    '#686875','#ff8994','#b6e890','#ffdc98','#91c7ff','#e2a4fa','#8ce5ed','#ffffff')))
PALETTE['yellow'] = PALETTE['brown']
PALETTE['brightyellow'] = PALETTE['brightbrown']


def color(value):
    if value in PALETTE:
        return PALETTE[value]
    if isinstance(value, str) and re.fullmatch(r'[0-9a-fA-F]{6}', value):
        return '#' + value.lower()
    return ''


def project_row(line, columns, default):
    runs = []
    default = getattr(line, "default", default)
    for x in range(columns):
        char = line.get(x, default)
        style = (color(char.fg), color(char.bg), bool(char.bold), bool(char.italics),
                 bool(char.underscore), bool(char.strikethrough), bool(char.reverse))
        data = char.data
        # A wide continuation always belongs to the previous cell's run.
        if runs and (not data or tuple(runs[-1][3:]) == style):
            runs[-1][0] += 1
            runs[-1][1] += data
        else:
            runs.append([1, data, x, *style])
    return runs


def transcript_row(line, columns, default):
    """Preserve terminal rows and wide-cell text; omit right padding."""
    default = getattr(line, "default", default)
    # History rows can predate a resize. Keep their existing cells, within
    # the worker's maximum supported width.
    width = min(180, max(columns, max(line, default=-1) + 1))
    return ''.join(line.get(x, default).data for x in range(width)).rstrip(' ')


def transcript(screen, columns, rows, max_units=MAX_TRANSCRIPT_UNITS):
    """Return a bounded suffix of retained scrollback plus the live screen.

    pyte stores terminal cells, not original stdout: soft wraps are physical
    rows, overwritten/cleared text and discarded history cannot be recovered,
    and styles, cursor movement and escape sequences are not represented.
    A full history deque conservatively signals possible earlier eviction.
    This does not change viewport offset or consume history.
    """
    remaining = max(0, min(MAX_TRANSCRIPT_UNITS, max_units))
    history = screen.history.top
    truncated = bool(history.maxlen and len(history) == history.maxlen)
    chunks = deque()
    # Walk newest-first and stop when the budget is exhausted. Avoid building
    # a complete scrollback string (and preserve complete surrogate pairs).
    lines = chain((screen.buffer.get(i, {}) if hasattr(screen.buffer, 'get')
                   else screen.buffer[i] for i in range(rows - 1, -1, -1)),
                  reversed(history))
    for line in lines:
        if chunks:
            if not remaining:
                truncated = True
                break
            remaining -= 1
            chunks.appendleft('\n')
        value = transcript_row(line, columns, screen.default_char)
        encoded = value.encode('utf-16-le')
        units = len(encoded) // 2
        if units > remaining:
            if remaining:
                chunks.appendleft(encoded[-2 * remaining:].decode('utf-16-le', errors='ignore'))
            truncated = True
            break
        chunks.appendleft(value)
        remaining -= units
    return dict(text=''.join(chunks), truncated=truncated)


class Frames:
    """A viewport is based on a bounded history followed by the live screen.

    A reset is mandatory after resize, visibility changes or explicit resync.
    Sequence numbers describe publications, not PTY reads.
    """
    def __init__(self):
        self.previous = None
        self.cells = None
        self.columns = 0
        self.sequence = 0
        self.offset = 0

    def reset(self):
        self.previous = None
        self.cells = None

    def scroll(self, amount, history_length):
        self.offset = max(0, min(history_length, self.offset + amount))

    def frame(self, screen, cols, rows, closed=False):
        history = screen.history.top
        self.offset = min(self.offset, len(history))
        start = len(history) - self.offset
        # Only materialize visible history, not the entire scrollback buffer.
        viewport = list(islice(history, start, min(len(history), start + rows))) if self.offset else []
        viewport.extend(screen.buffer[i] for i in range(rows - len(viewport)))
        reset = self.previous is None or len(self.previous) != rows or self.columns != cols
        projected, snapshots, changed = [], [], []
        for i, line in enumerate(viewport):
            default = getattr(line, 'default', screen.default_char)
            # pyte cells are immutable, but its row dictionaries mutate in
            # place. Compare snapshots rather than trusting dirty flags:
            # scrolling, combining marks and default-cell changes all matter.
            if not reset and default == self.cells[i][0] and line == self.cells[i][1]:
                row, snapshot = self.previous[i], self.cells[i]
            else:
                row = project_row(line, cols, default)
                snapshot = (default, dict(line))
            if reset or row != self.previous[i]:
                changed.append([i, row])
            projected.append(row)
            snapshots.append(snapshot)
        self.previous, self.cells, self.columns = projected, snapshots, cols
        self.sequence += 1
        return dict(sequence=self.sequence, reset=reset, changes=changed, columns=cols, rows=rows,
                    cursorX=screen.cursor.x, cursorY=screen.cursor.y,
                    cursorVisible=not closed and not self.offset and not screen.cursor.hidden,
                    offset=self.offset, history=len(history))
