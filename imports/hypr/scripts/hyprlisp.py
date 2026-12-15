#!/usr/bin/env python3
"""Compile and run one HyprLisp dispatcher action without reloading Hyprland."""

import argparse
import os
from pathlib import Path
import re
import subprocess
import sys


ROOT = Path(__file__).resolve().parents[1]
READER_PLUGIN = ROOT / "lisp" / "hyprlisp-reader.fnl"
MACRO_PATH = ROOT / "lisp" / "?.fnl"
DISPATCHER_CALL = re.compile(
    r"hl\.dsp\.[A-Za-z_][A-Za-z0-9_]*(?:\.[A-Za-z_][A-Za-z0-9_]*)*\(.*\)",
    re.DOTALL,
)

MACRO_IMPORT = """\
(import-macros {:dsp dsp
                :run run
                :close-window close-window
                :float-window float-window
                :cycle-window cycle-window
                :fake-fullscreen fake-fullscreen
                :layout layout
                :focus-direction focus-direction
                :switch-workspace switch-workspace
                :move-window move-window
                :toggle-special toggle-special
                :drag-window drag-window
                :resize-window resize-window}
               :hyprlisp)
"""


def parse_args():
    parser = argparse.ArgumentParser(
        description=(
            "Compile a single HyprLisp dispatcher expression and send it to "
            "the running Hyprland session. This does not reload the config."
        ),
        epilog=(
            "Examples: hyprlisp.py '(switch-workspace 2)' ; "
            "printf '%s\\n' '(run \"notify-send live\")' | hyprlisp.py"
        ),
    )
    parser.add_argument(
        "--fennel",
        default=os.environ.get("FENNEL", "fennel"),
        help="Fennel executable (default: $FENNEL or fennel)",
    )
    parser.add_argument(
        "--file",
        type=Path,
        help="read the dispatcher expression from a Fennel source file",
    )
    parser.add_argument(
        "expression",
        nargs="*",
        help="one HyprLisp dispatcher expression; otherwise read stdin",
    )
    args = parser.parse_args()
    if args.file and args.expression:
        parser.error("pass either --file or an expression, not both")
    return args


def read_expression(args):
    if args.file:
        return args.file.expanduser().read_text(encoding="utf-8")
    if args.expression:
        return " ".join(args.expression)
    if sys.stdin.isatty():
        raise ValueError("provide an expression, --file, or pipe Fennel on stdin")
    return sys.stdin.read()


def compile_dispatcher(fennel, expression):
    source = f"{MACRO_IMPORT}\n{expression.strip()}\n"
    command = [
        fennel,
        "--plugin",
        str(READER_PLUGIN),
        "--add-macro-path",
        str(MACRO_PATH),
        "--compile",
        "-",
    ]
    result = subprocess.run(
        command,
        cwd=ROOT,
        input=source,
        text=True,
        capture_output=True,
        check=False,
    )
    if result.returncode:
        raise RuntimeError(result.stderr or result.stdout)
    compiled = result.stdout.strip()
    if not compiled.startswith("return "):
        raise ValueError("expression must compile to one Hyprland dispatcher call")
    dispatcher = compiled[len("return ") :].strip()
    if not DISPATCHER_CALL.fullmatch(dispatcher):
        raise ValueError(
            "only a single direct hl.dsp.* dispatcher call can run live"
        )
    if result.stderr:
        sys.stderr.write(result.stderr)
    return dispatcher


def main():
    args = parse_args()
    try:
        expression = read_expression(args)
        if not expression.strip():
            raise ValueError("empty HyprLisp expression")
        dispatcher = compile_dispatcher(args.fennel, expression)
    except (OSError, RuntimeError, ValueError) as error:
        print(f"hyprlisp: {error}", file=sys.stderr)
        return 1

    try:
        result = subprocess.run(
            ["hyprctl", "dispatch", dispatcher],
            cwd=ROOT,
            text=True,
            capture_output=True,
            check=False,
        )
    except OSError as error:
        print(f"hyprlisp: could not run hyprctl: {error}", file=sys.stderr)
        return 1

    if result.stdout:
        sys.stdout.write(result.stdout)
    if result.stderr:
        sys.stderr.write(result.stderr)
    return result.returncode


if __name__ == "__main__":
    sys.exit(main())
