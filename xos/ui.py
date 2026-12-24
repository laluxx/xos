"""Tiny dependency-free pixel UI, with deterministic reduced-motion fallbacks."""
import contextlib
import os
import shutil
import sys
import time
from dataclasses import dataclass

LOGO = (
    "#   #  ###   ####",
    " # #  #   # #    ",
    "  #   #   #  ### ",
    " # #  #   #     #",
    "#   #  ###  #### ",
)
RESET = "\x1b[0m"
ACCENT = "\x1b[38;2;131;245;193m"
MUTED = "\x1b[38;2;125;146;172m"


@dataclass(frozen=True)
class Capabilities:
    color: bool
    animation: bool


def compilation_buffer(env=None):
    env = os.environ if env is None else env
    return "compile" in env.get("INSIDE_EMACS", "").split(",")


def capabilities(stream=None, env=None):
    stream = sys.stdout if stream is None else stream
    env = os.environ if env is None else env
    # M-x compile offers a pty, but its buffer cannot move a cursor or answer a
    # menu. It does render color (ansi-color-compilation-filter).
    buffer = compilation_buffer(env)
    tty = stream.isatty() and (buffer or env.get("TERM", "dumb") != "dumb")
    mode = env.get("XOS_COLOR", "auto")
    color = "NO_COLOR" not in env and (mode == "always" or (mode != "never" and tty))
    return Capabilities(color, tty and color and not buffer and env.get("XOS_NO_ANIMATION") != "1")


def animation_frames(steps=16):
    pixels = [(y, x) for y, row in enumerate(LOGO) for x, char in enumerate(row) if char == "#"]
    pixels.sort(key=lambda point: ((point[1] * 13 + point[0] * 7) % 23, point))
    for step in range(1, steps + 1):
        visible = set(pixels[:len(pixels) * step // steps])
        yield tuple("".join("#" if (y, x) in visible else " " for x in range(len(row)))
                    for y, row in enumerate(LOGO))


@contextlib.contextmanager
def terminal_session(stream=None):
    stream = sys.stdout if stream is None else stream
    tty = stream.isatty() and not compilation_buffer()
    try:
        if tty:
            stream.write("\x1b[?25l")
            stream.flush()
        yield
    finally:
        if tty:
            stream.write(RESET + "\x1b[?25h")
            stream.flush()


def shapes(pixels):
    """Two pixel rows per line, so every pixel is a square block of text."""
    rows = list(pixels) + [" " * len(pixels[0])] * (len(pixels) % 2)
    return ["".join(" ▄▀█"[2 * (top == "#") + (bottom == "#")] for top, bottom in zip(*pair))
            for pair in zip(rows[::2], rows[1::2])]


KEYS = [
        "  [1] system plan          [2] headless test",
        "  [3] Wayland playground   [4] emit ISO",
        "  [5] build VM            [6] boot VM",
        "  [d] make doctor         [c] make check",
        "  [h] hardware report      [j] install journal",
        "  [i] imported configs    [q] leave", "",
        "  make run ARGS=--help    make test", ""]
# A compilation buffer or a log cannot press keys: name the command instead.
COMMANDS = [
        "  make iso                        build the installer image",
        "  make test                       regression and desktop tests",
        "  make check                      validate sources and outputs",
        "  make doctor                     tools, store and disk space",
        "  make run ARGS=--vm              boot the desktop in a VM",
        "  make run ARGS=--refresh-current ship this machine's desktop",
        "  make run ARGS=--help            everything else", ""]


def dashboard(width=80, color=False, pixels=None, keys=True):
    width = max(1, width)
    pixels = LOGO if pixels is None else pixels
    title = ["", "XOS / 0.1.0", ""]
    art = ["  " + row for row in shapes(pixels)]
    lines = title + art + ["", "  YOUR SYSTEM. EVERY PIXEL.",
        "  locked sources / Wayland / live images", "",] + (KEYS if keys else COMMANDS)
    clipped = [line[:width] for line in lines]
    if color:
        return "\n".join((ACCENT if 3 <= i < 6 else MUTED if i == 8 else "")
                         + line + RESET for i, line in enumerate(clipped))
    return "\n".join(clipped)


def welcome(animate=True):
    caps = capabilities()
    width = shutil.get_terminal_size((80, 24)).columns
    if not caps.animation or not animate:
        interactive = sys.stdin.isatty() and sys.stdout.isatty() and not compilation_buffer()
        print(dashboard(width, caps.color, keys=interactive), flush=True)
        return
    with terminal_session():
        for pixels in animation_frames():
            sys.stdout.write("\x1b[H\x1b[2J" + dashboard(width, True, pixels))
            sys.stdout.flush()
            time.sleep(0.035)


def menu(action):
    """Line input keeps native terminal editing, signals, and accessibility."""
    while True:
        try:
            choice = input("  xos > ").strip().lower()
        except EOFError:
            return 0
        if choice in {"q", "quit", "exit"}:
            return 0
        if choice in action:
            code = action[choice]()
            if code:
                print(f"  action returned {code}; logs above contain the error")
        elif choice:
            print("  Choose 1–6, d, c, h, j, i, or q.")


def status_line(status, label, detail=''):
    """Consistent semantic status colors without escapes in redirected output."""
    color = {'OK': '38;2;131;245;193', 'PASS': '38;2;131;245;193', 'DONE': '38;2;131;245;193',
             'WARN': '38;2;246;207;131', 'FAIL': '38;2;255;129;151', 'SKIP': '38;2;125;146;172',
             'ADD': '38;2;131;245;193', 'REMOVE': '38;2;255;129;151', 'META': '38;2;246;207;131',
             'START': '38;2;155;170;255'}.get(status, '36')
    badge = f'{status:6}'
    if capabilities().color:
        badge = f'\x1b[1;{color}m{badge}{RESET}'
    print(f'  {badge}  {label}' + (f'  ·  {detail}' if detail else ''), flush=True)
