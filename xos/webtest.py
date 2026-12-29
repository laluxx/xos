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


def browser_environment(directory):
    """Keep a disposable browser away from the owner's desktop and keyring."""
    environment = dict(os.environ)
    for key, name in (('HOME', 'home'), ('XDG_CONFIG_HOME', 'config'),
                      ('XDG_CACHE_HOME', 'cache'), ('XDG_DATA_HOME', 'data'),
                      ('XDG_STATE_HOME', 'state'), ('XDG_RUNTIME_DIR', 'runtime')):
        path = directory / name
        path.mkdir(parents=True, mode=0o700, exist_ok=True)
        environment[key] = str(path)
    for key in list(environment):
        if key.startswith(('DBUS_', 'GNOME_KEYRING_')) or key in {
                'SSH_AUTH_SOCK', 'DISPLAY', 'WAYLAND_DISPLAY', 'XAUTHORITY',
                'DESKTOP_STARTUP_ID', 'XDG_ACTIVATION_TOKEN'}:
            environment.pop(key)
    # An absent address triggers desktop-bus discovery. An explicit private,
    # nonexistent socket fails immediately without activating host services.
    environment['DBUS_SESSION_BUS_ADDRESS'] = 'unix:path=' + str(directory / 'no-session-bus')
    environment['DBUS_SYSTEM_BUS_ADDRESS'] = 'unix:path=' + str(directory / 'no-system-bus')
    return environment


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
            environment = browser_environment(Path(temporary))
            chrome = subprocess.Popen([browser, "--headless", "--no-sandbox", "--no-proxy-server", "--password-store=basic", "--disable-dev-shm-usage", "--disable-gpu", "--remote-debugging-port=0", f"--user-data-dir={temporary}", "about:blank"], env=environment, stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
            processes.append(chrome)
            port_file = Path(temporary) / "DevToolsActivePort"
            deadline = time.monotonic() + 15
            while not port_file.exists():
                if chrome.poll() is not None or time.monotonic() > deadline:
                    raise ValueError("headless browser did not become ready")
                time.sleep(0.1)
            debug_port = port_file.read_text().splitlines()[0]
            result = subprocess.run(["node", str(ROOT / "tests/browser_smoke.mjs"), debug_port, url, str(output)], env=environment, timeout=90)
            if result.returncode:
                raise ValueError(f"browser regression failed with exit {result.returncode}; see {output}")
            catalogue = compile_module("profiles.mon", source=(output / "exported-profiles.mon").read_text())
            profile = next(p for p in catalogue["profiles"] if p["id"] == "browser-test")
            assert profile["ancestry"] == ["core", "pixel", "browser-test"]
            assert {"gdb", "strace"} <= {p["nix"] for p in profile["manifest"]["packages"]}
            parent = next(p for p in catalogue['profiles'] if p['id'] == 'pixel')
            assert profile['manifest']['services'] == parent['manifest']['services']
            assert profile['manifest']['machine'] == parent['manifest']['machine']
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
