"""Disposable nested desktops and real headless tests, using private sockets."""
import datetime
import json
import os
import re
import shutil
import signal
import struct
import subprocess
import tempfile
import time
from contextlib import ExitStack
from pathlib import Path

from .backend import state_dir
from .config import ROOT, load_manifest, render
from .ui import status_line

TOOLS = ("weston", "Hyprland", "hyprctl", "quickshell", "kitty", "emacs", "grim", "dbus-daemon")


def missing_tools():
    return [tool for tool in TOOLS if not shutil.which(tool)]


def isolated_environment(directory):
    env = dict(os.environ)
    for key in list(env):
        if key.startswith(("HYPR", "AQ_", "WLR_", "UWSM_")) or key in {
                "DISPLAY", "WAYLAND_DISPLAY", "DBUS_SESSION_BUS_ADDRESS", "SESSION_MANAGER",
                "XDG_ACTIVATION_TOKEN", "DESKTOP_STARTUP_ID", "QT_QPA_PLATFORMTHEME", "QT_STYLE_OVERRIDE"}:
            env.pop(key, None)
    for key, name in [("HOME", "home"), ("XDG_CONFIG_HOME", "config"),
                      ("XDG_STATE_HOME", "state"), ("XDG_CACHE_HOME", "cache"),
                      ("XDG_DATA_HOME", "data"), ("XDG_RUNTIME_DIR", "runtime")]:
        path = directory / name
        path.mkdir(parents=True, mode=0o700, exist_ok=True)
        env[key] = str(path)
    env.update({"DBUS_SESSION_BUS_ADDRESS": f"unix:path={directory}/runtime/bus",
                "DBUS_SYSTEM_BUS_ADDRESS": "unix:path=/nonexistent/xos-system-bus",
                "XDG_CONFIG_DIRS": str(directory / "config"),
                "AQ_BACKEND": "wayland", "QT_QUICK_BACKEND": "software",
                "QT_QPA_PLATFORM": "wayland", "XDG_SESSION_TYPE": "wayland",
                "XDG_CURRENT_DESKTOP": "Hyprland", "HYPRLAND_NO_SD_NOTIFY": "1", "HYPRLAND_NO_SD_VARS": "1",
                "HYPRLAND_NO_SD_TARGET": "1",
                "PYTHONPATH": str(ROOT), "PYTHONDONTWRITEBYTECODE": "1"})
    env['XOS_INSTALL_PROGRESS'] = str(directory / 'install/progress.json')
    return env


def prepare_config(directory):
    theme = load_manifest()["theme"]
    config = directory / "config"
    config.mkdir(parents=True, exist_ok=True)
    for source, target in [("shell.qml.in", "quickshell/shell.qml"),
                           ("InstallIsland.qml.in", "quickshell/InstallIsland.qml"),
                           ("kitty.conf.in", "kitty/kitty.conf"),
                           ("init.el.in", "emacs/init.el"),
                           ("hyprland.lua.in", "hypr/hyprland.lua"),
                           ("hyprland.conf.in", "hypr/hyprland.conf")]:
        path = config / target
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(render((ROOT / "desktop" / source).read_text(), theme))
    shutil.copyfile(ROOT / "desktop/early-init.el", config / "emacs/early-init.el")
    shutil.copyfile(ROOT / "desktop/xos-journal.el", config / "emacs/xos-journal.el")
    return config


def png_size(path):
    data = path.read_bytes()[:24]
    if len(data) != 24 or data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR":
        raise ValueError(f"invalid PNG screenshot: {path}")
    return struct.unpack(">II", data[16:24])


def wait_for(predicate, description, timeout=20):
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        result = predicate()
        if result:
            return result
        time.sleep(0.15)
    raise ValueError(f"timed out waiting for {description}")


def compositor_sockets(runtime):
    return sorted(path for path in runtime.glob('wayland-*')
                  if re.fullmatch(r'wayland-[0-9]+', path.name) and path.is_socket())


class Desktop:
    def __init__(self, directory, personal=False):
        self.directory = directory
        self.directory.mkdir(parents=True, mode=0o700, exist_ok=True)
        self.env = isolated_environment(directory)
        # Hyprland embeds a ~60-character signature in its Unix socket path.
        # Keep runtime paths short even when artifact storage is deeply nested.
        self.runtime = tempfile.TemporaryDirectory(prefix="xos-")
        self.env["XDG_RUNTIME_DIR"] = self.runtime.name
        self.env["DBUS_SESSION_BUS_ADDRESS"] = f"unix:path={self.runtime.name}/bus"
        self.personal = personal
        if personal:
            from .personal import prepare
            home=Path(self.env['HOME'])
            self.env.update(XOS_PLAYGROUND='1', XDG_CONFIG_HOME=str(home/'.config'),
                            XDG_STATE_HOME=str(home/'.local/state'), XDG_DATA_HOME=str(home/'.local/share'))
            self.env['XOS_LAPTOP_STATUS']=str(directory/'laptop.json')
            (directory/'laptop.json').write_text('{}\n')
            prepare(ROOT/'personal', home, playground=True)
            self.config=home/'.config'
        else:
            self.config = prepare_config(directory)
        self.processes = []
        self.files = ExitStack()
        self.signature = None

    def start(self, name, command, env=None):
        log = self.files.enter_context((self.directory / f"{name}.log").open("w"))
        process = subprocess.Popen(command, env=env or self.env, cwd=ROOT, stdout=log,
                                   stderr=subprocess.STDOUT, start_new_session=True)
        self.processes.append((name, process))
        status_line("START", name, f"pid {process.pid} · {self.directory / (name + chr(46) + 'log')}")
        return process

    def close(self):
        if self.signature:
            try:
                subprocess.run(["hyprctl", "-i", self.signature, "dispatch", "hl.dsp.exit()"],
                               env=self.env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, timeout=3)
            except (OSError, subprocess.SubprocessError):
                pass
        for _, process in reversed(self.processes):
            try:
                os.killpg(process.pid, signal.SIGTERM)
            except ProcessLookupError:
                pass
        for _, process in reversed(self.processes):
            try:
                process.wait(timeout=3)
            except subprocess.TimeoutExpired:
                try:
                    os.killpg(process.pid, signal.SIGKILL)
                except ProcessLookupError:
                    pass
                process.wait(timeout=3)
        self.files.close()
        for path in Path(self.runtime.name).glob("hypr/*/hyprland.log"):
            shutil.copyfile(path, self.directory / "hyprland-runtime.log")
        self.runtime.cleanup()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()

    def ipc(self, command, as_json=True):
        argv = ["hyprctl", "-i", self.signature]
        if as_json:
            argv.append("-j")
        result = subprocess.run(argv + [command], env=self.env, capture_output=True,
                                text=True, timeout=5)
        if result.returncode:
            return None
        return json.loads(result.stdout) if as_json else result.stdout.strip()

    def boot(self, headless=True, parent_display=None):
        runtime = Path(self.env["XDG_RUNTIME_DIR"])
        self.start("dbus", ["dbus-daemon", "--session", "--nofork", "--nopidfile",
                            f"--address={self.env['DBUS_SESSION_BUS_ADDRESS']}"])
        wait_for(lambda: (runtime / "bus").exists(), "private D-Bus")
        if headless:
            self.start("weston", ["weston", "--backend=headless", "--renderer=gl", "--fake-seat", "--no-config",
                                   "--socket=xos-parent", "--idle-time=0", "--width=1280", "--height=800"])
            wait_for(lambda: (runtime / "xos-parent").exists(), "headless Weston socket")
            self.env["WAYLAND_DISPLAY"] = "xos-parent"
        else:
            self.env["WAYLAND_DISPLAY"] = parent_display
        version = subprocess.run(["Hyprland", "--version"], capture_output=True, text=True, timeout=10).stdout
        match = re.search(r"Hyprland\s+(\d+)\.(\d+)", version)
        lua = bool(match and tuple(map(int, match.groups())) >= (0, 55))
        config = self.config / "hypr" / ("hyprland.lua" if lua else "hyprland.conf")
        compositor_env = dict(self.env)
        from .native import native_library
        library = native_library()
        if library.exists():
            compositor_env["LD_LIBRARY_PATH"] = str(library.parent) + ":" + compositor_env.get("LD_LIBRARY_PATH", "")
        command = (["start-hyprland", "--no-nixgl", "--", "--config", str(config)]
                   if shutil.which("start-hyprland") else ["Hyprland", "--config", str(config)])
        compositor = self.start("hyprland", command, compositor_env)

        def find_instance():
            if compositor.poll() is not None:
                raise ValueError(f"Hyprland exited with {compositor.returncode}; see {self.directory}/hyprland.log")
            for path in (runtime / "hypr").glob("*/.socket.sock"):
                return path.parent.name
            return None
        self.signature = wait_for(find_instance, "nested Hyprland IPC")
        self.env["HYPRLAND_INSTANCE_SIGNATURE"] = self.signature
        monitors = wait_for(lambda: self.ipc("monitors"), "nested monitor")
        sockets = compositor_sockets(runtime)
        if len(sockets) != 1:
            raise ValueError(f"expected one private compositor socket, found {sockets}")
        self.env["WAYLAND_DISPLAY"] = sockets[0].name
        config_errors = self.ipc("configerrors", as_json=False)
        if config_errors:
            raise ValueError(f"Hyprland configuration errors: {config_errors}")
        if self.personal:
            self.start('awww', ['awww-daemon'])
            self.start('wallpaper', ['sh', str(self.config/'hypr/scripts/restore-wallpaper.sh')])
            self.start('quickshell', ['quickshell', '--path', str(self.config/'quickshell/shell.qml')])
            wait_for(lambda: "impasto-bar" in json.dumps(self.ipc("layers")), "current desktop island", timeout=40)
            return monitors
        self.start("quickshell", ["quickshell", "--path", str(self.config / "quickshell/shell.qml")])
        self.start("kitty", ["kitty", "--class", "xos-terminal", "--title", "XOS / terminal",
                              "--config", str(self.config / "kitty/kitty.conf"),
                              "--override", "allow_remote_control=socket-only",
                              "--listen-on", f"unix:{runtime}/kitty",
                              "python3", "-B", "-m", "xos", "run", "--no-animation"])
        marker = json.dumps(str(self.directory / "emacs.ready"))
        ready = f'(run-with-timer 0.5 nil (lambda () (redisplay t) (write-region "xos-init-ready" nil {marker} nil (quote silent))))'
        self.start("emacs", ["emacs", "-Q", "--load", str(self.config / "emacs/early-init.el"),
                              "--load", str(self.config / "emacs/init.el"), "--eval", ready])
        wait_for(lambda: "xos-bar" in json.dumps(self.ipc("layers")), "Quickshell panel")
        status_line("OK", "Desktop processes", "compositor and shell ready")
        return monitors

    def terminal_text(self):
        socket = f"unix:{self.env['XDG_RUNTIME_DIR']}/kitty"
        result = subprocess.run(["kitty", "@", "--to", socket, "get-text", "--extent", "all"],
                                env=self.env, capture_output=True, text=True, timeout=5)
        if not result.returncode and "XOS /" in result.stdout and "xos >" in result.stdout:
            return result.stdout
        return None


def artifact_dir(kind):
    stamp = datetime.datetime.now(datetime.timezone.utc).strftime("%Y%m%dT%H%M%SZ")
    return state_dir() / "artifacts" / f"{kind}-{stamp}-{os.getpid()}"


def personal_test():
    missing=missing_tools()
    if missing:
        raise ValueError('Personal desktop integration tools missing: '+', '.join(missing))
    directory=artifact_dir('personal')
    result={'status':'failed','checks':[]}
    try:
        with Desktop(directory, personal=True) as desktop:
            monitors=desktop.boot()
            result['checks'] += ['private HOME and buses', 'current Hyprland configuration', 'full current island']
            def wallpaper():
                process=subprocess.run(['awww','query'],env=desktop.env,capture_output=True,text=True,timeout=5)
                return process.returncode == 0 and 'gradient.jpg' in process.stdout
            wait_for(wallpaper,'current wallpaper restoration',timeout=30)
            result['checks'].append('gradient wallpaper restored')
            time.sleep(2)
            path=directory/'desktop.png'
            subprocess.run(['grim','-o',monitors[0]['name'],str(path)],env=desktop.env,check=True,capture_output=True,timeout=10)
            result['screenshot']=str(path)
            from .laptop import status
            sample={'id':'ui-protocol-fixture','path':'/dev/fixture','size':256*1024**3,'model':'Disposable UI fixture'}
            def observe_state(expected):
                response=subprocess.run(['quickshell','ipc','--path',str(desktop.config/'quickshell/shell.qml'),
                                         'call','xosInstall','status'],env=desktop.env,capture_output=True,text=True,timeout=5)
                return response.returncode == 0 and json.loads(response.stdout).get('state') == expected
            entry=lambda tone,text:{'tone':tone,'text':text}
            log=[entry('phase','==> Check this machine'),entry('success','ok: Disposable UI fixture · 256 GiB · /dev/fixture'),
                 entry('warning','skip: USB stick · 14 GiB · /dev/sdz · USB drive')]
            copying=log+[entry('phase','==> Copy your desktop'),entry('command','$ nixos-install --root /mnt')]+[
                entry('package',f'+ fixture-package-{number}') for number in range(12)]
            second=sample|{'id':'second','path':'/dev/second','model':'Second fixture'}
            for name,row in [('review',status('review',[sample],log=log)),
                             ('review-choice',status('review',[sample,second],log=log)),
                             ('installing',status('installing',[],4,'realize-system',log=copying,measured={'done':640,'total':1000})),
                             ('failed',status('failed',[],4,'realize-system','nixos-install exited 1',copying+[entry('danger','error: fixture')])),
                             ('blocked',status('blocked',[],message='Boot this USB in UEFI mode to install XOS',log=log[:1])),
                             ('complete',status('complete',[],8,'ready-to-reboot',log=copying+[entry('success','ok: XOS is installed')]))]:
                destination=directory/'laptop.json'
                temporary=directory/'laptop.tmp'; temporary.write_text(json.dumps(row)); temporary.replace(destination)
                wait_for(lambda:observe_state(row['state']),'island '+name+' protocol')
                time.sleep(1)
                subprocess.run(['grim','-o',monitors[0]['name'],str(directory/('island-'+name+'.png'))],
                               env=desktop.env,check=True,capture_output=True,timeout=10)
            result['checks'].append('review, installation and completion in the captured island (UI protocol fixtures)')
            # At rest the island is a capsule with progress on its edge; the
            # pointer opens the log and leaving folds it back.
            def show(name,row):
                destination=directory/'laptop.json'; temporary=directory/'laptop.tmp'
                temporary.write_text(json.dumps(row)); temporary.replace(destination)
                wait_for(lambda:observe_state(row['state']),'island '+name+' protocol')
            def picture(name):
                subprocess.run(['grim','-o',monitors[0]['name'],str(directory/('island-'+name+'.png'))],
                               env=desktop.env,check=True,capture_output=True,timeout=10)
            def opened():
                response=subprocess.run(['quickshell','ipc','--path',str(desktop.config/'quickshell/shell.qml'),
                                         'call','xosInstall','status'],env=desktop.env,capture_output=True,text=True,timeout=5)
                return json.loads(response.stdout).get('open')
            def pointer(x,y):
                # A hand moves through many positions; one warp is not a motion.
                for step in range(6):
                    desktop.ipc(f'dispatch hl.dsp.cursor.move({{x={x+step*3},y={y}}})',as_json=False); time.sleep(.05)
            middle=monitors[0]['width']//2
            for name,row in [('rest-installing',status('installing',[],4,'realize-system',log=copying,measured={'done':640,'total':1000})),
                             ('rest-complete',status('complete',[],3,'restart',log=copying+[entry('success','ok: your desktop is ready')],plan='finish'))]:
                pointer(middle,600)
                show(name,row)
                wait_for(lambda:opened() is False,name+' folds without the pointer',timeout=8)
                time.sleep(1); picture(name)
                pointer(middle,18)
                wait_for(lambda:opened() is True,name+' opens under the pointer',timeout=5)
                time.sleep(1); picture(name+'-hover')
                pointer(middle,600)
                wait_for(lambda:opened() is False,name+' folds after the pointer leaves',timeout=8)
            result['checks'].append('hover opens the installation log and leaving folds it')
            result['status']='passed'
    except (OSError,ValueError,subprocess.SubprocessError) as error:
        result['error']=str(error)
    directory.mkdir(parents=True,exist_ok=True)
    (directory/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    print('XOS / PERSONAL DESKTOP / '+result['status']+' / '+str(directory),flush=True)
    if result['status'] != 'passed':
        print(result['error'],flush=True)
        return 1
    return 0


def headless_test():
    missing = missing_tools()
    if missing:
        print(f"FAIL headless Wayland tools missing: {', '.join(missing)}")
        print("Use the pinned Nix check on a working Nix host: make test ARGS=--vm")
        return 1
    directory = artifact_dir("headless")
    print(f"XOS / headless Wayland test\nArtifacts: {directory}", flush=True)
    result = {"status": "failed", "checks": []}
    try:
        with Desktop(directory) as desktop:
            monitors = desktop.boot()
            result["checks"].extend(["private D-Bus", "headless Weston", "nested Hyprland", "valid compositor config", "Quickshell panel"])
            def clients_ready():
                clients = desktop.ipc("clients") or []
                classes = {client.get("class", "").lower() for client in clients}
                return clients if "xos-terminal" in classes and any("emacs" in name for name in classes) else None
            clients = wait_for(clients_ready, "Kitty and Emacs Wayland windows", timeout=30)
            result["clients"] = [{"class": client.get("class"), "title": client.get("title")} for client in clients]
            result["checks"].extend(["Kitty window", "Emacs window"])
            terminal_text = wait_for(desktop.terminal_text, "rendered XOS terminal dashboard")
            (directory / "terminal.txt").write_text(terminal_text)
            wait_for(lambda: (directory / "emacs.ready").exists(), "Emacs initialization and redisplay")
            result["checks"].extend(["terminal dashboard content", "Emacs initialized"])
            time.sleep(0.35)
            screenshot = directory / "desktop.png"
            subprocess.run(["grim", "-o", monitors[0]["name"], str(screenshot)],
                           env=desktop.env, check=True, capture_output=True, timeout=10)
            width, height = png_size(screenshot)
            if width < 640 or height < 400:
                raise ValueError(f"screenshot too small: {width}x{height}")
            result["checks"].append("rendered screenshot")
            result["screenshot"] = {"path": str(screenshot), "width": width, "height": height}
            result["status"] = "passed"
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        result["error"] = str(error)
        print(f"FAIL {error}", flush=True)
    finally:
        directory.mkdir(parents=True, exist_ok=True)
        (directory / "result.json").write_text(json.dumps(result, indent=2) + "\n")
    if result["status"] == "passed":
        print("PASS " + ", ".join(result["checks"]), flush=True)
        print(f"Screenshot: {directory}/desktop.png", flush=True)
        return 0
    print(f"Logs: {directory}", flush=True)
    return 1


def local_playground():
    missing = missing_tools()
    if missing:
        raise ValueError(f"missing local Wayland tools: {', '.join(missing)}")
    display = os.environ.get("WAYLAND_DISPLAY")
    if not display:
        raise ValueError("a Wayland session is required for a visible playground; use make test for headless")
    parent = display if display.startswith("/") else str(Path(os.environ["XDG_RUNTIME_DIR"]) / display)
    directory = artifact_dir("playground")
    print(f"XOS / nested playground (host tools)\nLogs: {directory}\nClose with Super+Shift+Escape or Ctrl+C.", flush=True)
    with Desktop(directory) as desktop:
        desktop.boot(headless=False, parent_display=parent)
        compositor = next(process for name, process in desktop.processes if name == "hyprland")
        return compositor.wait()
