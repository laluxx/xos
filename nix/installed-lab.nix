# Test-only installed profile; no guest service is exported to physical media.
{ config, lib, pkgs, manifest, labGeneration, ... }:
let
  units = [ "systemd-journald.service" "dbus.service" "polkit.service" ]
    ++ lib.optional (builtins.elem "network" manifest.services) "NetworkManager.service"
    ++ lib.optional manifest.desktop "greetd.service";
in {
  fileSystems."/" = { device = "/dev/disk/by-label/XOS_LAB_ROOT"; fsType = "ext4"; };
  boot.initrd.availableKernelModules = [ "virtio_pci" "virtio_blk" "ext4" ];
  boot.kernelModules = [ "qemu_fw_cfg" ];
  boot.kernelParams = [ "console=ttyS0,115200n8" ];
  boot.loader.grub = { enable = true; device = "/dev/vda"; };
  boot.loader.timeout = 2;
  security.sudo.wheelNeedsPassword = lib.mkForce true;
  users.users.root.hashedPassword = "!";
  environment.etc."xos/lab-generation".text = "${labGeneration}\n";
  systemd.services.xos-installed-lab = {
    description = "Verify disk boot, generation changes and persistent journal";
    wantedBy = [ "multi-user.target" ];
    after = units ++ [ "nix-daemon.socket" ];
    requires = units ++ [ "nix-daemon.socket" ];
    unitConfig.ConditionPathExists = "/sys/firmware/qemu_fw_cfg/by_name/opt/xos/install-lab/raw";
    path = [ pkgs.coreutils pkgs.util-linux pkgs.systemd pkgs.gnugrep config.nix.package ];
    serviceConfig = { Type = "oneshot"; StandardOutput = "journal+console"; StandardError = "journal+console"; ExecStopPost = "${pkgs.runtimeShell} ${./lab-failure.sh}"; TimeoutStartSec = "5min"; };
    script = ''
      set -euo pipefail
      systemd-detect-virt --vm --quiet
      phase=$(tr -d '\000' < /sys/firmware/qemu_fw_cfg/by_name/opt/xos/install-lab/raw)
      test "$(findmnt -n -o LABEL /)" = XOS_LAB_ROOT
      current=$(readlink -f /run/current-system)
      profile=/nix/var/nix/profiles/system
      original=$(cat /var/lib/xos/install-lab)
      generation=$(cat /etc/xos/lab-generation)
      test "$(readlink -f "$profile")" = "$current"
      test "$(readlink -f "$(dirname "$profile")/system-1-link")" = "$original"
      for unit in ${lib.concatStringsSep " " units}; do systemctl is-active --quiet "$unit"; done
      test -d /var/log/journal
      case "$phase" in
        boot)
          test "$generation" = A
          test "$current" = "$original"
          test ! -e /var/lib/xos/lab-first-boot
          cat /proc/sys/kernel/random/boot_id > /var/lib/xos/lab-first-boot
          next=$(cat /etc/xos/lab-next)
          test "$next" != "$original"
          test -x "$next/bin/switch-to-configuration"
          printf '%s\n' "$next" > /var/lib/xos/lab-next
          nix-env --profile "$profile" --set "$next"
          test "$(readlink -f "$profile")" = "$next"
          "$next/bin/switch-to-configuration" boot
          printf 'XOS_LAB_FIRST_BOOT_V1\n' | systemd-cat -t xos-install-lab
          marker=XOS_LAB_BOOTED_V1
          ;;
        upgrade)
          test "$generation" = B
          test "$current" = "$(cat /var/lib/xos/lab-next)"
          test "$(readlink -f "$(dirname "$profile")/system-2-link")" = "$current"
          test "$(cat /var/lib/xos/lab-first-boot)" != "$(cat /proc/sys/kernel/random/boot_id)"
          journalctl -b -1 -t xos-install-lab --no-pager -o cat | grep -Fx XOS_LAB_FIRST_BOOT_V1
          cat /proc/sys/kernel/random/boot_id > /var/lib/xos/lab-second-boot
          nix-env --profile "$profile" --rollback
          test "$(readlink -f "$profile")" = "$original"
          "$original/bin/switch-to-configuration" boot
          printf 'XOS_LAB_SECOND_BOOT_V1\n' | systemd-cat -t xos-install-lab
          marker=XOS_LAB_UPGRADED_V1
          ;;
        rollback)
          test "$generation" = A
          test "$current" = "$original"
          test "$(readlink -f "$(dirname "$profile")/system-2-link")" = "$(cat /var/lib/xos/lab-next)"
          test "$(cat /var/lib/xos/lab-second-boot)" != "$(cat /proc/sys/kernel/random/boot_id)"
          test "$(cat /var/lib/xos/lab-first-boot)" != "$(cat /proc/sys/kernel/random/boot_id)"
          journalctl -b -1 -t xos-install-lab --no-pager -o cat | grep -Fx XOS_LAB_SECOND_BOOT_V1
          journalctl -b -2 -t xos-install-lab --no-pager -o cat | grep -Fx XOS_LAB_FIRST_BOOT_V1
          marker=XOS_LAB_ROLLED_BACK_V1
          ;;
        *) exit 1 ;;
      esac
      journalctl --flush
      journalctl --sync
      sync
      printf '%s\n' "$marker" > /dev/ttyS0
      systemctl --no-block poweroff
    '';
  };
}
