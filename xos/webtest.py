"""Real native HTTP and headless browser regression, with owned process cleanup."""
import os
import signal
import socket
import subprocess
import tempfile
import time
import urllib.request
from pathlib import Path

from .backend import state_dir
from .config import ROOT
from .monad import compile_module


def run():
    browser = os.environ.get("XOS_BROWSER")
    if not browser:
        candidates = sorted((Path.home() / ".cache/ms-playwright").glob("chromium_headless_shell-*/chrome-headless-shell-linux64/chrome-headless-shell"))
        browser = str(candidates[-1]) if candidates else None
    if not browser or not Path(browser).is_file():
        raise ValueError("headless Chromium unavailable; set XOS_BROWSER to its executable")
    output = state_dir() / "website-test"
    output.mkdir(parents=True, exist_ok=True)
    with socket.socket() as reservation:
        reservation.bind(("127.0.0.1", 0))
        port = reservation.getsockname()[1]
    url = f"http://127.0.0.1:{port}"
    processes = []
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    with tempfile.TemporaryDirectory(prefix="xos-browser-") as temporary, (output / "server.log").open("w") as log:
        try:
            server = subprocess.Popen(["make", "--no-print-directory", "serve", "ARGS=", f"PORT={port}"], cwd=ROOT, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
            processes.append(server)
            deadline = time.monotonic() + 210
            while time.monotonic() < deadline:
                if server.poll() is not None:
                    raise ValueError(f"make serve exited; see {output / 'server.log'}")
                try:
                    with opener.open(url + "/health", timeout=2) as reply:
                        if reply.status == 200 and b"XOS / Monad / healthy" in reply.read():
                            break
                except OSError:
                    time.sleep(0.1)
            else:
                raise ValueError("native website readiness timed out")
            for path in ("/", "/style.css", "/app.js", "/profiles.json", "/releases.json", "/profiles.mon", "/decoration.svg", "/xos-mark.svg"):
                with opener.open(url + path, timeout=10) as reply:
                    assert reply.status == 200 and reply.read(), path
                print(f"HTTP 200 {path}", flush=True)
            chrome = subprocess.Popen([browser, "--headless", "--no-sandbox", "--no-proxy-server", "--disable-dev-shm-usage", "--disable-gpu", "--remote-debugging-port=0", f"--user-data-dir={temporary}", "about:blank"], stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
            processes.append(chrome)
            port_file = Path(temporary) / "DevToolsActivePort"
            deadline = time.monotonic() + 15
            while not port_file.exists():
                if chrome.poll() is not None or time.monotonic() > deadline:
                    raise ValueError("headless browser did not become ready")
                time.sleep(0.1)
            debug_port = port_file.read_text().splitlines()[0]
            result = subprocess.run(["node", str(ROOT / "tests/browser_smoke.mjs"), debug_port, url, str(output)], timeout=90)
            if result.returncode:
                raise ValueError(f"browser regression failed with exit {result.returncode}; see {output}")
            catalogue = compile_module("profiles.mon", source=(output / "exported-profiles.mon").read_text())
            profile = next(p for p in catalogue["profiles"] if p["id"] == "browser-test")
            assert profile["ancestry"] == ["core", "pixel", "browser-test"]
            assert {"gdb", "strace"} <= {p["nix"] for p in profile["manifest"]["packages"]}
            print(f"PASS / exported branch compiled by Monad\nScreenshots: {output}", flush=True)
            return 0
        finally:
            for process in reversed(processes):
                try:
                    os.killpg(process.pid, signal.SIGTERM)
                    process.wait(timeout=5)
                except (ProcessLookupError, subprocess.TimeoutExpired):
                    try:
                        os.killpg(process.pid, signal.SIGKILL)
                    except ProcessLookupError:
                        pass
                    process.wait()
