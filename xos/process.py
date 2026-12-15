"""A quiet build stream with honest indeterminate progress and durable logs."""
import os
import signal
import subprocess
import sys
import time

from .ui import ACCENT, RESET, capabilities, terminal_session


def run_logged(command, label, path):
    path.parent.mkdir(parents=True, exist_ok=True)
    try:
        log = path.open("x")
    except FileExistsError:
        path = path.with_name(f"{path.stem}-{os.getpid()}-{time.time_ns()}{path.suffix}")
        log = path.open("x")
    print(f"XOS / {label}\nLog: {path}", flush=True)
    frames = ["▪···", "·▪··", "··▪·", "···▪", "··▪·", "·▪··"]
    start = time.monotonic()
    caps = capabilities()
    with log:
        process = subprocess.Popen(command, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            if caps.animation:
                with terminal_session():
                    frame = 0
                    while process.poll() is None:
                        sys.stdout.write(f"\r  {ACCENT}{frames[frame % len(frames)]}{RESET}  {label}  {time.monotonic() - start:.0f}s")
                        sys.stdout.flush()
                        frame += 1
                        time.sleep(0.1)
                    sys.stdout.write("\r\x1b[2K")
            code = process.wait()
        except BaseException:
            try:
                os.killpg(process.pid, signal.SIGINT)
                process.wait(timeout=5)
            except (ProcessLookupError, subprocess.TimeoutExpired):
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                process.wait()
            raise
    print(f"{'DONE' if code == 0 else 'FAIL'} / {label} / {time.monotonic() - start:.1f}s", flush=True)
    if code:
        print("\n".join(path.read_text(errors="replace").splitlines()[-24:]), flush=True)
    return code
