# The stick's memory of a start, and readable text instead of a black screen.
{ pkgs, lib, ... }:
let
  tools = builtins.readFile ./recorder.sh;
  # Both halves of the start; the early one has only the initrd's own tools.
  loop = part: offset: size: ''
    ${tools}
    stick=
    while :; do
      [ -n "$stick" ] || stick=$(find_stick) || true
      if [ -n "$stick" ]; then
        { facts ${part}; echo "-- journal"; journalctl -b -o short-monotonic --no-pager | tail -c 1500000; } 2>&1 | record ${toString offset} ${toString size} || true
      fi
      up=$(cut -d. -f1 /proc/uptime)
      if [ -z "$stick" ] && [ "$up" -lt 60 ]; then sleep 0.3; continue; fi
      if [ "$up" -lt 300 ]; then sleep 5; else sleep 60; fi
    done
  '';
in {
  boot.initrd.systemd.initrdBin = [ pkgs.gnugrep pkgs.coreutils ];
  boot.initrd.systemd.services.xos-recorder = {
    description = "Record the early start on the stick";
    wantedBy = [ "initrd.target" ];
    after = [ "systemd-journald.service" ];
    before = [ "initrd-switch-root.target" ];
    conflicts = [ "initrd-switch-root.target" ];
    unitConfig.DefaultDependencies = false;
    serviceConfig = { Type = "simple"; TimeoutStopSec = 3; };
    script = loop "early" 1 3;
  };
  # Still looking for the stick after 40 seconds: say so.
  boot.initrd.systemd.services.xos-early-watch = {
    description = "Explain a start that is stuck early";
    wantedBy = [ "initrd.target" ];
    before = [ "initrd-switch-root.target" ];
    conflicts = [ "initrd-switch-root.target" ];
    unitConfig.DefaultDependencies = false;
    serviceConfig = { Type = "simple"; TimeoutStopSec = 3; };
    script = ''
      ${tools}
      sleep 40
      timeout 5 plymouth quit || true
      while :; do
        { printf '\033[2J\033[H\n  XOS is stuck while starting. Please photograph this.\n\n'
          facts early | grep -v '^$' | head -n 40; journalctl -b -p warning -n 12 -o cat --no-pager; } > /dev/tty0 2>&1
        sleep 15
      done
    '';
  };

  systemd.services.xos-recorder = {
    description = "Record this start on the stick";
    wantedBy = [ "sysinit.target" ];
    unitConfig.DefaultDependencies = false;
    after = [ "systemd-journald.service" ];
    conflicts = [ "shutdown.target" ];
    path = [ pkgs.gnugrep pkgs.coreutils pkgs.systemd ];
    serviceConfig = { TimeoutStopSec = 3; Nice = 10; IOSchedulingClass = "idle"; };
    script = loop "live" 4 4;
  };
  # A system already installed here may have failed to start. Read its log, and
  # only read: no journal replay, unmounted before the installer looks.
  systemd.services.xos-recorder-installed = {
    description = "Copy the installed system's last log to the stick";
    wantedBy = [ "multi-user.target" ];
    after = [ "systemd-udev-settle.service" ];
    before = [ "xos-laptop-installer.service" ];
    path = [ pkgs.gnugrep pkgs.coreutils pkgs.systemd pkgs.util-linux ];
    serviceConfig = { Type = "oneshot"; TimeoutStartSec = 15; PrivateMounts = true; };
    script = ''
      ${tools}
      disk=/dev/disk/by-label/XOS_ROOT
      [ -e "$disk" ] || exit 0
      stick=$(find_stick) || exit 0
      mkdir -p /run/xos-last && mount -o ro,noload "$disk" /run/xos-last || exit 0
      { journalctl -D /run/xos-last/var/log/journal --list-boots --no-pager | tail -n 8
        timeout 8 journalctl -D /run/xos-last/var/log/journal -o short-monotonic --no-pager -n 12000 | tail -c 3500000; } 2>&1 | record 8 4 || true
      umount /run/xos-last
    '';
  };
  # The installer draws itself within seconds. After 45 it has not: show why.
  systemd.services.xos-screen-watch = {
    description = "Show text when the installer screen does not appear";
    wantedBy = [ "sysinit.target" ];
    unitConfig.DefaultDependencies = false;
    conflicts = [ "shutdown.target" ];
    path = [ pkgs.gnugrep pkgs.coreutils pkgs.systemd pkgs.kbd pkgs.plymouth ];
    script = ''
      ${tools}
      drawn() { journalctl -b -q -g 'Configuration Loaded' -n 1 --no-pager | grep -q .; }
      for second in $(seq 45); do if drawn; then exit 0; fi; sleep 1; done
      timeout 5 plymouth quit || true
      timeout 5 chvt 8 || { timeout 10 systemctl kill -s KILL cage-tty1.service; timeout 5 chvt 8 || true; }
      until drawn; do
        { printf '\033[2J\033[H\n  XOS could not open its screen yet. Please photograph this.\n\n'
          facts live | grep -v '^$' | head -n 34
          journalctl -b _UID=1000 + _SYSTEMD_UNIT=cage-tty1.service -n 14 -o cat --no-pager; } > /dev/tty8 2>&1
        sleep 10
      done
      timeout 5 chvt 1
    '';
  };
}
