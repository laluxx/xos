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
  accessPoint = pkgs.writeText "xos-access-point.conf" ''
    interface=wlan1
    ssid=XOS Test
    hw_mode=g
    channel=1
    wpa=2
    wpa_key_mgmt=WPA-PSK
    rsn_pairwise=CCMP
    wpa_passphrase=disposable
  '';
  bluetoothController = pkgs.writeText "xos-virtual-controller.py" ''
    import os, time
    controller = os.open("/dev/vhci", os.O_RDWR)
    os.write(controller, bytes([255, 0]))
    time.sleep(600)
  '';
in
pkgs.testers.runNixOSTest {
  name = "xos-desktop-boot";
  nodes.machine = { lib, ... }: {
    imports = [ ./desktop.nix ];
    _module.args = common;
    virtualisation = { memorySize = 4096; cores = 2; graphics = true; };
    # NixOS test VMs switch the supplicant off. Release images keep it on, and
    # personal-service-policy checks that, so test what actually ships.
    networking.wireless.enable = lib.mkOverride 5 true;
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
    # Wi-Fi: a simulated radio joins a real WPA2 access point through the
    # island's own script, as the desktop user, and receives a lease.
    machine.succeed("modprobe mac80211_hwsim radios=2")
    machine.wait_until_succeeds("test -e /sys/class/net/wlan1/phy80211/name")
    machine.succeed("ip netns add ap; ${pkgs.iw}/bin/iw phy $(cat /sys/class/net/wlan1/phy80211/name) set netns name ap")
    machine.succeed("ip -n ap address add 10.77.0.1/24 dev wlan1")
    machine.succeed("systemd-run --unit=xos-test-ap ip netns exec ap ${pkgs.hostapd}/bin/hostapd ${accessPoint}")
    machine.succeed("systemd-run --unit=xos-test-dhcp ip netns exec ap ${pkgs.dnsmasq}/bin/dnsmasq --keep-in-foreground --conf-file=/dev/null --port=0 --bind-interfaces --interface=wlan1 --dhcp-range=10.77.0.10,10.77.0.20")
    wifi = "python3 ~/.config/quickshell/scripts/network.py "
    machine.wait_until_succeeds(as_user(wifi + "rescan") + " | grep 'XOS Test'", timeout=60)
    machine.succeed(as_user(wifi + "connect \"XOS Test\" disposable"))
    machine.succeed("ip -4 address show wlan0 | grep 10.77.0.")
    machine.succeed("test -s '/etc/NetworkManager/system-connections/XOS Test.nmconnection'")
    # Bluetooth: an appearing controller must start the daemon by itself, and
    # the desktop user must be able to reach it.
    machine.succeed("modprobe hci_vhci")
    machine.succeed("systemd-run --unit=xos-test-bluetooth ${pkgs.python3}/bin/python3 ${bluetoothController}")
    machine.wait_for_unit("bluetooth.service")
    machine.succeed(as_user("busctl --system tree org.bluez") + " | grep /org/bluez")
    # Actual captured shortcuts must launch clients. Calling emacsclient or
    # Kitty directly would not prove binding behavior.
    machine.send_key("meta_l-ret")
    machine.wait_until_succeeds(as_user("hyprctl -i 0 -j clients") + " | ${pkgs.jq}/bin/jq -e 'any(.class == \"kitty\")'")
    terminal = next(client for client in ipc("clients") if client["class"] == "kitty")
    # An application opened from the launcher, by keyboard, as a person does it.
    # It must also outlive the bar that opened it.
    machine.send_key("meta_l-spc")
    machine.sleep(3)
    machine.send_chars("firefox", delay=0.05)
    machine.sleep(2)
    machine.screenshot("launcher")
    machine.send_key("ret")
    machine.wait_until_succeeds(as_user("hyprctl -i 0 -j clients") + " | ${pkgs.jq}/bin/jq -e 'any(.class | test(\"firefox\"))'", timeout=90)
    machine.succeed(as_user("systemctl --user restart xos-island.service"))
    machine.sleep(3)
    machine.succeed(as_user("hyprctl -i 0 -j clients") + " | ${pkgs.jq}/bin/jq -e 'any(.class | test(\"firefox\"))'")
    machine.succeed("pkill -u l -f firefox")
    machine.wait_until_fails(as_user("hyprctl -i 0 -j clients") + " | ${pkgs.jq}/bin/jq -e 'any(.class | test(\"firefox\"))'")
    machine.wait_until_succeeds("su l -c 'XDG_RUNTIME_DIR=/run/user/1000 hyprctl -i 0 -j layers' | grep impasto-bar")
    machine.succeed(as_user("pokeget --version | grep -Fx 'pokeget 1.6.7'"))
    machine.succeed(as_user("test -s ~/.config/pokeget/banlist; test -x ~/.local/bin/pokeget-ban-last"))
    machine.wait_until_succeeds(as_user("test -s ~/.config/pokeget/last-name"))
    # The captured .bashrc runs in the login shell, and its commands exist.
    machine.succeed("test $(getent passwd l | cut -d: -f7 | xargs basename) = bash; ! command -v fish")
    machine.succeed(as_user("bash -ic 'type c l ex clone; alias l2; command -v lsd exa dust lf fzf gh unzip 7z xrandr'"))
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
