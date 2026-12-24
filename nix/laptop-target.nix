{ lib, pkgs, xosPackages, xosSource, ... }:
{
  imports = [ ./disk.nix ];
  # The island greets a new installation once, with its log.
  # Two graphics chips take seconds to appear; an early Hyprland aborts.
  systemd.services.display-manager.serviceConfig.ExecStartPre = [ "-+${pkgs.systemd}/bin/udevadm settle --timeout=10" ];
  systemd.services.xos-welcome = {
    wantedBy = [ "multi-user.target" ];
    before = [ "display-manager.service" ];
    unitConfig.ConditionPathExists = [ "/var/lib/xos/finish.log" "!/var/lib/xos/welcomed" ];
    environment = { PYTHONPATH = "${xosSource}"; PYTHONDONTWRITEBYTECODE = "1"; };
    serviceConfig = { Type = "oneshot"; ExecStart = "${pkgs.python3}/bin/python3 -B -m xos.firstboot welcome"; };
  };
  # This observer writes no disk or profile and runs only with a QEMU token.
  systemd.services.xos-laptop-verify = {
    wantedBy = [ "graphical.target" ];
    after = [ "display-manager.service" ];
    unitConfig.ConditionPathExists = "/sys/firmware/qemu_fw_cfg/by_name/opt/xos/laptop-test/raw";
    serviceConfig = { Type = "oneshot"; TimeoutStartSec = "3min"; };
    path = [ pkgs.coreutils pkgs.systemd pkgs.util-linux pkgs.gnugrep pkgs.procps pkgs.hyprland xosPackages.editor ];
    script = ''
      set -eu
      test "$(tr -d '\000' < /sys/firmware/qemu_fw_cfg/by_name/opt/xos/laptop-test/raw)" = verify
      systemd-detect-virt --vm --quiet
      test ! -e /etc/xos/live-installer.json
      test -s /var/lib/xos/installation.json
      test "$(readlink -f /nix/var/nix/profiles/system)" = "$(readlink -f /run/current-system)"
      test "$(findmnt -no FSTYPE /)" = ext4
      grep -q '^l:\$6\$' /etc/shadow
      for count in $(seq 1 90); do
        if runuser -u l -- env XDG_RUNTIME_DIR=/run/user/1000 systemctl --user is-active --quiet xos-island.service \
          && runuser -u l -- env XDG_RUNTIME_DIR=/run/user/1000 systemctl --user is-active --quiet emacs.service \
          && runuser -u l -- env XDG_RUNTIME_DIR=/run/user/1000 hyprctl -i 0 -j layers | grep -q impasto-bar \
          && runuser -u l -- env XDG_RUNTIME_DIR=/run/user/1000 emacsclient --eval '(fboundp (quote laluxx/delete-or-insert-pair))' | grep -qx t; then
          printf '\nXOS_LAPTOP_BOOTED_V1\n' > /dev/ttyS0
          exit 0
        fi
        sleep 1
      done
      exit 1
    '';
  };
}
