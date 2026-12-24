# The installed first system, offline, joins a WPA2 network from its own screen
# using only the keyboard. Without this a laptop could never finish installing.
{ pkgs, common }:
let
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
  dated = pkgs.writeShellScript "xos-dated-reply" ''
    printf 'HTTP/1.1 200 OK\r\nDate: Fri, 25 Dec 2026 12:00:00 GMT\r\nContent-Length: 0\r\n\r\n'
  '';
in pkgs.testers.runNixOSTest {
  name = "xos-first-boot-wifi";
  nodes.machine = { lib, ... }: {
    imports = [ ./seed.nix ];
    _module.args = common;
    virtualisation = { memorySize = 2048; cores = 2; graphics = true; };
    # Test VMs switch the supplicant off; the release keeps it on.
    networking.wireless.enable = lib.mkOverride 5 true;
    boot.consoleLogLevel = lib.mkForce 7;
  };
  testScript = ''
    import json
    import time
    start_all()
    machine.wait_for_unit("cage-tty1.service")
    machine.wait_for_unit("NetworkManager.service")
    machine.succeed("for card in $(ls /sys/class/net | grep -v lo); do ip link set $card down; done")
    machine.succeed("modprobe mac80211_hwsim radios=2")
    machine.wait_until_succeeds("test -e /sys/class/net/wlan1/phy80211/name")
    machine.succeed("ip netns add ap; ${pkgs.iw}/bin/iw phy $(cat /sys/class/net/wlan1/phy80211/name) set netns name ap")
    machine.succeed("ip -n ap address add 10.77.0.1/24 dev wlan1; ip -n ap link set lo up")
    machine.succeed("systemd-run --unit=ap ip netns exec ap ${pkgs.hostapd}/bin/hostapd ${accessPoint}")
    # The access point also answers as the package cache, so "online" is real.
    machine.succeed("systemd-run --unit=dhcp ip netns exec ap ${pkgs.dnsmasq}/bin/dnsmasq --keep-in-foreground --conf-file=/dev/null --no-resolv --no-hosts --bind-interfaces --interface=wlan1 --dhcp-range=10.77.0.10,10.77.0.20 --address=/cache.nixos.org/10.77.0.1")
    machine.succeed("systemd-run --unit=cache ip netns exec ap ${pkgs.socat}/bin/socat TCP-LISTEN:443,fork,reuseaddr /dev/null")
    system = "/nix/store/" + "a" * 32 + "-nixos-system-xos-test"
    machine.succeed("mkdir -p /var/lib/xos; echo '" + json.dumps({"schema": 1, "system": system}) + "' > /var/lib/xos/pending.json")
    machine.succeed("systemctl start --no-block xos-first-boot.service")
    machine.wait_until_succeeds("grep -q 'XOS Test' /run/xos-installer/network.json", timeout=90)
    machine.sleep(3)
    machine.screenshot("networks")
    machine.send_key("tab")
    machine.send_key("ret")
    machine.sleep(1)
    machine.send_chars("wrong-password\n")
    machine.wait_until_succeeds("journalctl -u xos-first-boot | grep 'Could not join'", timeout=90)
    machine.succeed("test -z \"$(ls /etc/NetworkManager/system-connections)\"")
    machine.screenshot("refused")
    machine.send_chars("disposable\n")
    machine.wait_until_succeeds("ip -4 address show wlan0 | grep 10.77.0.", timeout=90)
    machine.wait_until_succeeds("grep -q '\"online\": true' /run/xos-installer/network.json", timeout=60)
    machine.wait_until_succeeds("grep -q 'Download your desktop' /run/xos-installer/install.log", timeout=60)
    machine.succeed("stat -c %a /etc/NetworkManager/system-connections/* | grep -x 600")
    machine.fail("grep -r disposable /run/xos-installer")
    machine.fail("journalctl | grep -v kernel | grep disposable")
    machine.screenshot("joined")

    # The next start uses the saved network and asks nothing.
    machine.succeed("systemctl stop xos-first-boot.service; nmcli device disconnect wlan0; rm /run/xos-installer/network.json")
    machine.succeed("systemctl start --no-block xos-first-boot.service")
    machine.wait_until_succeeds("grep -q '\"joining\": \"XOS Test\"' /run/xos-installer/network.json", timeout=20)
    machine.fail("grep -q '\"ssid\": \"XOS Test\", \"signal\"' /run/xos-installer/network.json")
    machine.sleep(2)
    machine.screenshot("rejoining")
    # No time server answers here: the date comes from the package cache.
    machine.succeed("systemd-run --unit=dated ip netns exec ap ${pkgs.socat}/bin/socat TCP-LISTEN:80,fork,reuseaddr EXEC:${dated}")
    machine.succeed("date --set 2023-05-15")
    machine.succeed("nmcli device connect wlan0")
    machine.wait_until_succeeds("grep -q '\"online\": true, \"ssid\": \"XOS Test\"' /run/xos-installer/network.json", timeout=40)
    machine.succeed("test $(ls /etc/NetworkManager/system-connections | wc -l) = 1")
    machine.sleep(2)
    machine.screenshot("rejoined")
    machine.wait_until_succeeds("date --utc +%F | grep -x 2026-12-25", timeout=60)
    machine.succeed("grep -q 'wrong date' /run/xos-installer/install.log")

    # The island: rests as a pill, opens under the pointer, and rests again.
    def island():
        return json.loads(machine.succeed("runuser -u l -- env XDG_RUNTIME_DIR=/run/user/1000 ${pkgs.quickshell}/bin/quickshell ipc --pid $(pgrep -o -u l quickshell) call installer status"))
    def show(state, percent):
        machine.succeed("${pkgs.python3}/bin/python3 -c 'import json,os; p=\"/run/xos-installer/laptop.json\"; r=json.load(open(p)); r.update(state=\"" + state + "\",percent=" + str(percent) + "); open(p+\".t\",\"w\").write(json.dumps(r)); os.replace(p+\".t\",p)'")
    def pointer(x, y):
        qmp = machine.qmp_client
        assert qmp is not None
        events: list = [{"type": "abs", "data": {"axis": axis, "value": int(value * 32767)}} for axis, value in (("x", x), ("y", y))]
        arguments: dict = {"events": events}
        qmp.send("input-send-event", arguments)
    def settles(wanted, timeout=20):
        for _ in range(timeout * 2):
            if island()["open"] == wanted: break
            time.sleep(0.5)
        machine.sleep(1)
        assert island()["open"] == wanted, island()
    machine.succeed("systemctl stop xos-first-boot.service")
    pointer(0.02, 0.98)
    show("review", 0)
    machine.sleep(9)
    assert island()["open"] and not island()["docked"], "a question must stay where it is"
    show("installing", 62)
    settles(False)
    assert island()["height"] == 72, island()
    machine.screenshot("pill")
    pointer(0.5, 0.06)
    settles(True)
    machine.screenshot("hovered")
    machine.sleep(8)
    assert island()["open"], "it must stay open under the pointer"
    pointer(0.02, 0.98)
    settles(False, 5)
    machine.send_key("spc")
    settles(True, 3)
    show("complete", 100)
    machine.sleep(2)
    assert island()["open"], "completion opens the island"
    machine.screenshot("done")
    settles(False)
    machine.screenshot("done-pill")
    pointer(0.5, 0.06)
    settles(True, 3)
  '';
}
