"""Renderer contracts tested without a Qt compositor or optional pyte."""
from collections import namedtuple, deque
from pathlib import Path
from types import SimpleNamespace
import sys
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'scripts'))
from terminal_frame import Frames, project_row, color
from terminal_dependencies import activate_local

activate_local()

Cell = namedtuple('Cell','data fg bg bold italics underscore strikethrough reverse', defaults=(' ','default','default',False,False,False,False,False))
DEFAULT = Cell()


def screen():
    return SimpleNamespace(history=SimpleNamespace(top=deque(maxlen=5)), buffer=[{} for _ in range(4)],
                           cursor=SimpleNamespace(x=0,y=0,hidden=False), default_char=DEFAULT)


class TerminalFrames(unittest.TestCase):
    def test_style_and_wide_continuation(self):
        line = {0: Cell('界','red'), 1: Cell('','red'), 2: Cell('a','red'), 3: Cell('x','00ff00')}
        runs = project_row(line, 5, DEFAULT)
        self.assertEqual([(r[0],r[1],r[2],r[3]) for r in runs], [(3,'界a',0,color('red')),(1,'x',3,'#00ff00'),(1,' ',4,'')])
        self.assertEqual(color('bogus'), '')

    def test_delta_and_reset(self):
        s = screen(); f = Frames()
        initial = f.frame(s, 10, 4)
        self.assertTrue(initial['reset']); self.assertEqual(len(initial['changes']), 4)
        s.buffer[2][3] = Cell('z', bold=True)
        delta = f.frame(s,10,4)
        self.assertFalse(delta['reset']); self.assertEqual([x[0] for x in delta['changes']], [2])
        self.assertEqual(delta['sequence'], 2)
        self.assertEqual(f.frame(s,10,4)['changes'], [])
        f.reset(); self.assertTrue(f.frame(s,10,4)['reset'])

    def test_projection_cache_matches_full_projection(self):
        s = screen(); f = Frames(); previous = None
        for index in range(50):
            s.buffer[index % 4][index % 10] = Cell(str(index % 10), bold=index % 2 == 0)
            if index % 5 == 0:
                s.history.top.append({0: Cell(str(index % 10))})
            f.scroll((index % 3) - 1, len(s.history.top))
            if index % 7 == 0:
                s.default_char = Cell(bg='red' if index % 2 else 'default')
            if index % 11 == 0:
                f.reset()
            frame = f.frame(s, 10, 4)
            if frame['reset']:
                previous = [None] * 4
            for y, runs in frame['changes']:
                previous[y] = runs
            viewport = list(s.history.top)[len(s.history.top)-f.offset:][:4] if f.offset else []
            viewport += s.buffer[:4-len(viewport)]
            self.assertEqual(previous, [project_row(line, 10, s.default_char) for line in viewport])

    def test_scrollback_cursor_and_bounds(self):
        s = screen(); f = Frames(); s.history.top.extend([{0:Cell('a')},{0:Cell('b')}])
        f.scroll(100, 2); result = f.frame(s, 10,4)
        self.assertEqual(result['offset'],2); self.assertFalse(result['cursorVisible'])
        self.assertTrue(result['changes'][0][1][0][1].startswith('a'))
        f.scroll(-100,2); self.assertTrue(f.frame(s,10,4)['cursorVisible'])
        self.assertFalse(f.frame(s,10,4,closed=True)['cursorVisible'])
        f.scroll(2,2); s.history.top.clear(); self.assertEqual(f.frame(s,10,4)['offset'],0)

    def test_real_pyte_projection_when_installed(self):
        try:
            import pyte
        except ImportError:
            self.skipTest('optional pyte unavailable')
        s = pyte.HistoryScreen(10,4,history=10); stream=pyte.ByteStream(s)
        stream.feed(b'\x1b[31mred\x1b[0m\r\n1\r\n2\r\n3\r\n4')
        f=Frames(); f.scroll(10,len(s.history.top)); frame=f.frame(s,10,4)
        self.assertGreater(frame['history'],0)
        self.assertEqual(frame['changes'][0][1][0][3], color('red'))
