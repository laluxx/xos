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
  '';
}
