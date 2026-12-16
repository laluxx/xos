{ pkgs, common }:
let
  personal = builtins.elem "personal" common.manifest.services;
  user = if personal then "l" else "xos";
  islandProbe = pkgs.writeText "xos-island-client-probe.qml" ''
    import QtQuick
    import Quickshell
    import "."
    ShellRoot {
      Timer { interval: 100; running: true; onTriggered: XosInstallService.refresh() }
      Timer {
        interval: 1000; running: true; repeat: true
        onTriggered: {
          if (XosInstallService.error.length) {
            console.error("ISLAND_CLIENT_FAILED: " + XosInstallService.error)
            Qt.quit()
          } else if (!XosInstallService.working) {
            console.log("ISLAND_CLIENT_OK")
            Qt.quit()
          }
        }
      }
    }
  '';
  transportPeer = pkgs.writeText "xos-island-client-peer.py" ''
    import json, os, socket, struct
    from pathlib import Path
    root=Path('/run/xos-installer');root.mkdir(exist_ok=True)
    with socket.socket(socket.AF_UNIX) as server:
        server.bind(str(root/'control.sock'))
        os.chmod(root/'control.sock',0o666)
        server.listen(1);server.settimeout(30)
        with server.accept()[0] as peer:
            peer.settimeout(10)
            uid=struct.unpack('3i',peer.getsockopt(socket.SOL_SOCKET,socket.SO_PEERCRED,12))[1]
            assert uid == 1000, uid
            request=b""
            while b'\n' not in request:
                data=peer.recv(1024)
                assert data and len(request)<4096
                request+=data
            assert json.loads(request) == {'action':'refresh'}
            (root/'client-observed').write_text('refresh from uid 1000')
            peer.sendall(b'{"ok":true}\n')
  '';
in
pkgs.testers.runNixOSTest {
  name = "xos-desktop-boot";
  nodes.machine = { ... }: {
    imports = [ ./desktop.nix ];
    _module.args = common;
    virtualisation = { memorySize = 4096; cores = 2; graphics = true; };
    environment.sessionVariables = { LIBGL_ALWAYS_SOFTWARE = "1"; WLR_RENDERER_ALLOW_SOFTWARE = "1"; };
  };
  testScript = ''
    start_all()
    machine.wait_for_unit("${if personal then "display-manager" else "greetd"}.service")
    machine.wait_for_unit("NetworkManager.service")
    machine.wait_for_unit("systemd-journald.service")
    machine.succeed("journalctl --boot --no-pager -n 10")
    machine.succeed("systemctl is-active dbus.service polkit.service")
    machine.succeed("test -d /var/log/journal")
    machine.wait_until_succeeds("pgrep -u ${user} Hyprland")
    machine.wait_until_succeeds("pgrep -u ${user} quickshell")
    machine.wait_until_succeeds("su ${user} -c 'XDG_RUNTIME_DIR=/run/user/1000 hyprctl -i 0 -j layers' | grep ${if personal then "impasto-bar" else "xos-bar"}")
    machine.succeed("test -r /etc/xos/dependencies.json")
    ${if personal then ''
    machine.wait_for_unit("xos-island.service", user="l")
    machine.wait_for_unit("emacs.service", user="l")
    import re, json, shlex
    def as_user(command):
        return "su l -c " + shlex.quote("XDG_RUNTIME_DIR=/run/user/1000 " + command)
    def ipc(command):
        return json.loads(machine.succeed(as_user("hyprctl -i 0 -j " + command)))
    machine.wait_until_succeeds(as_user("hyprctl -i 0 -j plugin list") + " | grep dynamic-cursors")
    assert {plugin["name"] for plugin in ipc("plugin list")} == {"dynamic-cursors", "hyprglass"}
    assert not any(ipc("configerrors")), ipc("configerrors")
    machine.wait_for_unit("systemd-resolved.service")
    machine.wait_for_unit("udisks2.service")
    machine.succeed("systemctl is-active --quiet cups.socket")
    machine.succeed(as_user("test -s ~/.config/user-dirs.dirs"))
    # Exercise the actual production QML Process and client with the user
    # manager's clean environment. A fake peer accepts refresh only; this
    # fixture has no installation engine and never opens a block device.
    machine.succeed("mkdir -p /tmp/island-client; cp ${islandProbe} /tmp/island-client/shell.qml; cp ${common.xosSource}/desktop/personal/XosInstallService.qml /tmp/island-client/")
    machine.succeed("printf 'singleton XosInstallService 1.0 XosInstallService.qml\\n' > /tmp/island-client/qmldir")
    machine.succeed("${pkgs.python3}/bin/python3 ${transportPeer} >/tmp/island-client-peer.log 2>&1 &")
    machine.wait_until_succeeds("test -S /run/xos-installer/control.sock")
    machine.succeed(as_user("env -u PYTHONPATH QT_QPA_PLATFORM=offscreen timeout 20 quickshell -p /tmp/island-client/shell.qml > /tmp/island-client-probe.log 2>&1"))
    machine.succeed("grep ISLAND_CLIENT_OK /tmp/island-client-probe.log && ! grep ISLAND_CLIENT_FAILED /tmp/island-client-probe.log")
    machine.succeed("grep -qx 'refresh from uid 1000' /run/xos-installer/client-observed")
    display = machine.succeed("su l -c 'XDG_RUNTIME_DIR=/run/user/1000 systemctl --user show-environment' | sed -n 's/^WAYLAND_DISPLAY=//p'").strip()
    assert re.fullmatch(r"wayland-[0-9]+", display), display
    machine.succeed(f"su l -c 'XDG_RUNTIME_DIR=/run/user/1000 WAYLAND_DISPLAY={display} awww query' | grep gradient.jpg")
    machine.wait_until_succeeds("su l -c 'XDG_RUNTIME_DIR=/run/user/1000 emacsclient --eval custom-enabled-themes' | grep kaolin-galaxy", timeout=90)
    # Actual captured shortcuts must launch clients. Calling emacsclient or
    # Kitty directly would not prove binding behavior.
    machine.send_key("meta_l-ret")
    machine.wait_until_succeeds(as_user("hyprctl -i 0 -j clients") + " | ${pkgs.jq}/bin/jq -e 'any(.class == \"kitty\")'")
    terminal = next(client for client in ipc("clients") if client["class"] == "kitty")
    machine.succeed(as_user("pokeget --version | grep -Fx 'pokeget 1.6.7'"))
    machine.succeed(as_user("test -s ~/.config/pokeget/banlist; test -x ~/.local/bin/pokeget-ban-last"))
    machine.wait_until_succeeds(as_user("test -s ~/.config/pokeget/last-name"))
    machine.send_key("meta_l-shift-2")
    machine.wait_until_succeeds(as_user("hyprctl -i 0 -j clients") + " | ${pkgs.jq}/bin/jq -e 'any(.class == \"kitty\" and .workspace.id == 2)'")
    machine.send_key("meta_l-2")
    machine.wait_until_succeeds(as_user("hyprctl -i 0 -j activeworkspace") + " | ${pkgs.jq}/bin/jq -e '.id == 2'")
    machine.send_key("meta_l-e")
    machine.wait_until_succeeds(as_user("hyprctl -i 0 -j clients") + " | ${pkgs.jq}/bin/jq -e 'any(.class == \"emacs\")'")
    machine.succeed(as_user("emacsclient --eval '(unless (equal emacs-version \"32.0.50\") (error \"Wrong editor\"))'"))
    machine.succeed(as_user("emacsclient --eval '(dolist (command (quote (laluxx/global-search laluxx/global-file-search consult-buffer consult-recent-file))) (unless (commandp command) (error \"Missing command %s\" command)))'"))
    machine.wait_until_succeeds("su l -c 'XDG_RUNTIME_DIR=/run/user/1000 emacsclient --eval custom-enabled-themes' | grep kaolin-galaxy", timeout=60)
    '' else ''
    machine.wait_until_succeeds("pgrep -u xos kitty")
    machine.succeed("su xos -c 'emacs --batch -Q --load /home/xos/.config/emacs/init.el --eval \"(unless (featurep (quote xos-init)) (kill-emacs 1))\"'")
    ''}
    machine.screenshot("xos-desktop")
  '';
}
