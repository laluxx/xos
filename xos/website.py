"""Launch the native Monad web app and stream its recorded ISO artifacts."""
import hashlib
import http.server
import json
import os
import re
import shutil
import signal
import socket
import subprocess
import tempfile
import time
import urllib.error
import urllib.request
from pathlib import Path

from .backend import state_dir
from .config import ROOT
from .monad import configured_compiler, toolchain_environment

_verified = {}


def _records(state):
    for path in sorted((state / "releases").glob("*.json")):
        try:
            record = json.loads(path.read_text())
            image = Path(record["path"]).resolve()
            allowed = image.is_relative_to(state.resolve()) or image.is_relative_to("/nix/store")
            if (not allowed or not image.is_file() or image.suffix != ".iso"
                    or not re.fullmatch(r"[a-z][a-z0-9-]{0,31}", record["profile"])
                    or not re.fullmatch(r"[0-9a-f]{64}", record["sha256"])
                    or not re.fullmatch(r"[A-Za-z0-9_.-]+\.iso", image.name)):
                continue
            stat = image.stat()
            if stat.st_size != record["bytes"]:
                continue
            key = (str(image), stat.st_ino, stat.st_mtime_ns, stat.st_size)
            if key not in _verified:
                with image.open("rb") as stream:
                    _verified[key] = hashlib.file_digest(stream, "sha256").hexdigest()
            if _verified[key] != record["sha256"]:
                continue
            yield record, image
        except (OSError, ValueError, KeyError, TypeError):
            continue


def release_catalog(state=None):
    state = state_dir() if state is None else state
    result = []
    for record, image in _records(state):
        base = f"/downloads/{record['profile']}/{record['sha256'][:16]}"
        result.append({"profile": record["profile"], "filename": image.name,
                       "bytes": record["bytes"], "sha256": record["sha256"],
                       "source_sha256": record["source_sha256"],
                       "build_seconds": record.get("build_seconds"), "boot_seconds": record.get("boot_seconds"),
                       "verification": record.get("verification", {}),
                       "download": base + ".iso", "checksum": base + ".sha256"})
    return result


def release_downloads(state=None):
    state = state_dir() if state is None else state
    result = {}
    for record, image in _records(state):
        base = f"/downloads/{record['profile']}/{record['sha256'][:16]}"
        result[base + ".iso"] = image
        result[base + ".sha256"] = f"{record['sha256']}  {image.name}\n".encode()
    return result


def byte_range(header, size):
    if not header:
        return 0, size - 1
    match = re.fullmatch(r"bytes=(\d*)-(\d*)", header)
    if not match or not any(match.groups()):
        raise ValueError("unsupported byte range")
    start, end = match.groups()
    if not start:
        count = int(end)
        if count <= 0:
            raise ValueError("empty suffix range")
        return max(0, size - count), size - 1
    start = int(start)
    end = min(int(end), size - 1) if end else size - 1
    if start >= size or end < start:
        raise ValueError("byte range outside image")
    return start, end


def build_native_site(port):
    from .monad import ensure_configured
    ensure_configured()
    compiler = configured_compiler()
    if compiler is None:
        raise ValueError("make serve requires Monad; run make run ARGS=--build-monad")
    assets = {
        "site-css": (ROOT / "website/style.css").read_text(),
        "site-javascript": (ROOT / "website/app.js").read_text(),
        "site-decoration": (ROOT / "website/decoration.svg").read_text(),
        "site-mark": (ROOT / "assets/xos-mark.svg").read_text(),
        "site-profiles": (ROOT / "profiles.json").read_text(),
        "site-releases": json.dumps(release_catalog()),
        "site-profile-source": (ROOT / "profiles.mon").read_text(),
    }
    source = (ROOT / "website/Server.mon").read_text()
    page = (ROOT / "XOS/WebPage.mon").read_text()
    key = hashlib.sha256((source + page + (ROOT / "toolchain.lock.json").read_text() + json.dumps(assets, sort_keys=True) + str(port)
                          + hashlib.sha256(compiler.read_bytes()).hexdigest()).encode()).hexdigest()
    directory = state_dir() / "website" / key[:20]
    executable = directory / "xos-web"
    if executable.exists():
        return executable
    directory.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="xos-web-") as temporary:
        work = Path(temporary)
        shutil.copytree(ROOT / "XOS", work / "XOS")
        exports = " ".join(["site-port", *assets])
        literals = [f"module XOS.SiteAssets [{exports}]", "", f"define site-port :: Int {port}", ""]
        for name, value in assets.items():
            literals.extend([f"define {name} :: String", "  " + json.dumps(value, ensure_ascii=False), ""])
        (work / "XOS/SiteAssets.mon").write_text("\n".join(literals))
        (work / "Main.mon").write_text(source)
        env = toolchain_environment(compiler, work)
        result = subprocess.run([str(compiler), "-q", str(work / "Main.mon"), "-o", str(executable)],
                                cwd=work, env=env, capture_output=True, text=True, timeout=180)
        (directory / "compile.log").write_text(result.stdout + result.stderr)
        if result.returncode:
            executable.unlink(missing_ok=True)
            raise ValueError("native Monad website compilation failed:\n" + (result.stderr or result.stdout)[-6000:])
    return executable


def handler_for(native_port, downloads):
    opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
    class Handler(http.server.BaseHTTPRequestHandler):
        server_version = "XOS"

        def do_HEAD(self):
            self.respond(head=True)

        def do_GET(self):
            self.respond(head=False)

        def respond(self, head):
            if self.path in downloads:
                return self.download(downloads[self.path], head)
            try:
                request = urllib.request.Request(f"http://127.0.0.1:{native_port}" + self.path,
                                                 method="HEAD" if head else "GET")
                try:
                    upstream = opener.open(request, timeout=10)
                except urllib.error.HTTPError as error:
                    upstream = error
                with upstream:
                    self.send_response(upstream.status)
                    for key, value in upstream.headers.items():
                        if key.lower() not in {"server", "date", "connection"}:
                            self.send_header(key, value)
                    self.end_headers()
                    if not head:
                        shutil.copyfileobj(upstream, self.wfile)
            except (BrokenPipeError, ConnectionResetError):
                pass
            except (OSError, urllib.error.URLError):
                self.send_error(502, "Native Monad application unavailable")

        def download(self, artifact, head):
            if isinstance(artifact, bytes):
                self.send_response(200)
                self.send_header("Content-Type", "text/plain; charset=utf-8")
                self.send_header("Content-Length", str(len(artifact)))
                self.end_headers()
                if not head:
                    self.wfile.write(artifact)
                return
            size = artifact.stat().st_size
            try:
                start, end = byte_range(self.headers.get("Range"), size)
            except ValueError:
                self.send_response(416)
                self.send_header("Content-Range", f"bytes */{size}")
                self.send_header("Content-Length", "0")
                self.end_headers()
                return
            ranged = bool(self.headers.get("Range"))
            self.send_response(206 if ranged else 200)
            self.send_header("Content-Type", "application/x-iso9660-image")
            self.send_header("Content-Disposition", f'attachment; filename="{artifact.name}"')
            self.send_header("Accept-Ranges", "bytes")
            self.send_header("Content-Length", str(end - start + 1))
            if ranged:
                self.send_header("Content-Range", f"bytes {start}-{end}/{size}")
            self.end_headers()
            if head:
                return
            try:
                with artifact.open("rb") as stream:
                    stream.seek(start)
                    remaining = end - start + 1
                    while remaining:
                        data = stream.read(min(1024 * 1024, remaining))
                        if not data:
                            break
                        self.wfile.write(data)
                        remaining -= len(data)
            except (BrokenPipeError, ConnectionResetError):
                pass

    return Handler


def serve(port=8080):
    if not 1 <= port <= 65535:
        raise ValueError("serve port must be between 1 and 65535")
    with socket.socket() as reservation:
        reservation.bind(("127.0.0.1", 0))
        native_port = reservation.getsockname()[1]
    print("XOS / compiling the native Monad website", flush=True)
    executable = build_native_site(native_port)
    downloads = release_downloads()
    server = http.server.ThreadingHTTPServer(("127.0.0.1", port), handler_for(native_port, downloads))
    log_path = executable.parent / "server.log"
    with log_path.open("w") as log:
        process = subprocess.Popen([str(executable)], stdout=log, stderr=subprocess.STDOUT, start_new_session=True)
        try:
            deadline = time.monotonic() + 30
            opener = urllib.request.build_opener(urllib.request.ProxyHandler({}))
            while time.monotonic() < deadline:
                if process.poll() is not None:
                    raise ValueError(f"native Monad server exited; see {log_path}")
                try:
                    with opener.open(f"http://127.0.0.1:{native_port}/health", timeout=1) as response:
                        if response.status == 200:
                            break
                except (OSError, urllib.error.URLError):
                    time.sleep(0.1)
            else:
                raise ValueError(f"native Monad server did not become ready; see {log_path}")
            print(f"XOS / local profile website\nhttp://127.0.0.1:{port}\nMonad log: {log_path}\nCtrl+C stops the server.", flush=True)
            server.serve_forever()
        finally:
            server.server_close()
            try:
                os.killpg(process.pid, signal.SIGTERM)
                process.wait(timeout=5)
            except (ProcessLookupError, subprocess.TimeoutExpired):
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                process.wait()
    return 0
