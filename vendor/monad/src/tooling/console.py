from __future__ import annotations

import os
import re
import shutil
import sys
import textwrap
import time
from dataclasses import dataclass, field

ANSI_RE = re.compile(r"\x1b\[[0-9;?]*[ -/]*[@-~]")


def timestamp_mode_from_env(raw: str | None = None) -> str:
    """Resolve Monad's event timestamp policy.

    Wall-clock timestamps are the default because nested tools (``./make``, the
    language runner, host contracts) are separate processes: a shared clock
    makes their interleaved logs directly comparable.  Relative mode remains
    useful for profiling-oriented captures, while ``off`` keeps very narrow
    terminals compact.
    """
    value = (raw if raw is not None else os.environ.get("MONAD_TIMESTAMPS", "wall")).strip().lower()
    if value in {"", "wall", "clock", "time", "on", "1", "true", "yes"}:
        return "wall"
    if value in {"elapsed", "relative", "rel"}:
        return "elapsed"
    if value in {"off", "none", "never", "0", "false", "no"}:
        return "off"
    return "wall"


def format_duration_ns(elapsed_ns: int) -> str:
    """Render a compact duration without throwing away sub-millisecond work."""
    elapsed_ns = max(0, int(elapsed_ns))
    if elapsed_ns < 1_000:
        return f"{elapsed_ns}ns"
    if elapsed_ns < 1_000_000:
        return f"{elapsed_ns / 1_000:.1f}µs"
    if elapsed_ns < 1_000_000_000:
        return f"{elapsed_ns / 1_000_000:.2f}ms"
    seconds = elapsed_ns / 1_000_000_000
    if seconds < 10:
        return f"{seconds:.3f}s"
    if seconds < 60:
        return f"{seconds:.2f}s"
    if seconds < 3600:
        minutes = int(seconds // 60)
        return f"{minutes}m{seconds - minutes * 60:04.1f}s"
    hours = int(seconds // 3600)
    minutes = int((seconds % 3600) // 60)
    return f"{hours}h{minutes:02d}m{seconds % 60:04.1f}s"


@dataclass(frozen=True)
class Theme:
    """Monad's restrained terminal palette.

    Color is hierarchy, not decoration: magenta identifies the product/sections,
    cyan identifies active commands and paths, and traffic-light colors are
    reserved for status.
    """

    brand: str = "1;35"
    accent: str = "1;36"
    success: str = "1;32"
    warning: str = "1;33"
    error: str = "1;31"
    strong: str = "1"
    muted: str = "2"
    rule: str = "2;35"
    accent_soft: str = "36"
    warning_soft: str = "33"
    error_soft: str = "31"


@dataclass
class Console:
    color: bool = True
    theme: Theme = field(default_factory=Theme)
    project: str = "monad"
    glyph_style: str = field(default_factory=lambda: glyph_style_from_env())
    timestamp_mode: str = field(default_factory=lambda: timestamp_mode_from_env())
    started_ns: int = field(default_factory=time.perf_counter_ns)

    def supports_glyph(self, glyph: str) -> bool:
        if self.glyph_style == "ascii":
            return False
        try:
            glyph.encode(sys.stdout.encoding or "utf-8")
            return True
        except Exception:
            return False

    def glyph(self, preferred: str, fallback: str) -> str:
        return preferred if self.supports_glyph(preferred) else fallback

    def paint(self, code: str, text: str) -> str:
        return f"\033[{code}m{text}\033[0m" if self.color else text

    def brand(self, text: str) -> str:
        return self.paint(self.theme.brand, text)

    def accent(self, text: str) -> str:
        return self.paint(self.theme.accent, text)

    def dim(self, text: str) -> str:
        return self.paint(self.theme.muted, text)

    def strong(self, text: str) -> str:
        return self.paint(self.theme.strong, text)

    @staticmethod
    def strip_ansi(text: str) -> str:
        return ANSI_RE.sub("", text)

    def visible_width(self, text: str) -> int:
        return len(self.strip_ansi(text))

    def width(self) -> int:
        try:
            value = shutil.get_terminal_size((96, 24)).columns
        except OSError:
            value = 96
        return max(40, min(value, 120))

    def rule(self, width: int | None = None) -> str:
        return self.glyph("─", "-") * max(1, width or self.width())

    def mark(self, kind: str) -> str:
        marks = {
            "bullet": ("◆", "*"),
            "contract": ("◇", "C"),
            "ok": ("✓", "OK"),
            "fail": ("✗", "X"),
            "warn": ("▲", "!"),
            "step": ("›", ">"),
            "note": ("•", "*"),
            "hint": ("↳", "->"),
        }
        preferred, fallback = marks[kind]
        return self.glyph(preferred, fallback)

    def timestamp(self) -> str:
        mode = timestamp_mode_from_env(self.timestamp_mode)
        if mode == "off":
            return ""
        if mode == "elapsed":
            elapsed_ns = max(0, time.perf_counter_ns() - self.started_ns)
            elapsed = elapsed_ns / 1_000_000_000
            if elapsed < 3600:
                minutes = int(elapsed // 60)
                return f"+{minutes:02d}:{elapsed - minutes * 60:06.3f}"
            hours = int(elapsed // 3600)
            minutes = int((elapsed % 3600) // 60)
            return f"+{hours:02d}:{minutes:02d}:{elapsed % 60:06.3f}"
        now_ns = time.time_ns()
        seconds = now_ns // 1_000_000_000
        millis = (now_ns // 1_000_000) % 1_000
        return f"{time.strftime('%H:%M:%S', time.localtime(seconds))}.{millis:03d}"

    def timestamp_prefix(self) -> str:
        stamp = self.timestamp()
        return f"{self.dim(stamp)}  " if stamp else ""

    def timestamp_gutter(self) -> str:
        stamp = self.timestamp()
        return " " * (len(stamp) + 2) if stamp else ""

    def header(self, title: str, subtitle: str | None = None) -> None:
        leader = f"{self.brand(self.mark('bullet'))} {self.brand(self.project)}"
        if title:
            leader += f"  {self.dim(self.glyph('·', '/'))}  {self.accent(title)}"
        print(self.timestamp_prefix() + leader)
        gutter = self.timestamp_gutter()
        if subtitle:
            for line in textwrap.wrap(
                subtitle,
                width=max(24, self.width() - len(gutter) - 2),
                break_long_words=False,
                break_on_hyphens=False,
            ) or [subtitle]:
                print(f"{gutter}  {self.dim(line)}")
        print(gutter + self.paint(self.theme.rule, self.rule(max(1, self.width() - len(gutter)))))

    def section(self, title: str) -> None:
        stamp = self.timestamp_prefix()
        prefix = f"{stamp}{self.brand(self.mark('bullet'))} {self.brand(title)} "
        remaining = max(3, self.width() - self.visible_width(prefix))
        print(f"{prefix}{self.dim(self.rule(remaining))}")

    def emit(self, prefix: str, message: str, *, stream=None, timestamp: bool = True) -> None:
        stream = stream or sys.stdout
        gutter = self.timestamp_prefix() if timestamp else self.timestamp_gutter()
        full_prefix = gutter + prefix
        available = max(18, self.width() - self.visible_width(full_prefix))
        lines = textwrap.wrap(
            message,
            width=available,
            break_long_words=False,
            break_on_hyphens=False,
            replace_whitespace=False,
        ) or [""]
        continuation = " " * self.visible_width(full_prefix)
        for index, line in enumerate(lines):
            print((full_prefix if index == 0 else continuation) + line, file=stream, flush=True)

    def ok(self, message: str) -> None:
        self.emit(f"{self.paint(self.theme.success, self.mark('ok'))} ", message)

    def fail(self, message: str) -> None:
        self.emit(f"{self.paint(self.theme.error, self.mark('fail'))} ", message, stream=sys.stderr)

    def warn(self, message: str) -> None:
        self.emit(f"{self.paint(self.theme.warning, self.mark('warn'))} ", message, stream=sys.stderr)

    def note(self, message: str) -> None:
        self.emit(f"{self.accent(self.mark('note'))} ", message)

    def step(self, message: str) -> None:
        self.emit(f"{self.accent(self.mark('step'))} ", message)

    def hint(self, message: str) -> None:
        self.emit(f"  {self.dim(self.mark('hint'))} ", self.dim(message))

    def pad_right(self, text: str, width: int) -> str:
        return text + " " * max(0, width - self.visible_width(text))

    def row(self, name: str, value: str, status: str | None = None) -> None:
        label_width = 20 if self.width() >= 70 else 14
        status_col = self.pad_right(status or "", 4)
        label = self.pad_right(self.dim(name), label_width)
        self.emit(f"  {status_col} {label} ", value, timestamp=False)


def color_enabled(mode: str = "always") -> bool:
    if "NO_COLOR" in os.environ or os.environ.get("CLICOLOR", "").strip() == "0":
        return False
    if mode == "never":
        return False
    if mode == "always":
        return True
    return (sys.stdout.isatty() or sys.stderr.isatty()) and os.environ.get("TERM", "") != "dumb"


def glyph_style_from_env() -> str:
    """Return the presentation glyph policy, independent of TTY detection.

    Unicode is deliberately the default: redirected output is commonly read in
    Emacs compilation buffers, which support the same rich glyphs as a terminal.
    MAKE_ASCII remains a compatibility override for narrow or legacy logs.
    """
    raw = os.environ.get("MONAD_GLYPHS", "").strip().lower()
    if not raw and os.environ.get("MAKE_ASCII", "").strip().lower() in {"1", "true", "yes", "on"}:
        raw = "ascii"
    return "ascii" if raw in {"ascii", "plain", "fallback"} else "unicode"
