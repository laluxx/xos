{ lib, pkgs, config, xosPackages, ... }:
let
  # Emitted from install.mon: the engine formats exactly what this system mounts.
  installer = builtins.fromJSON (builtins.readFile ../installer.json);
in {
  assertions = [ {
    assertion = config.users.users ? ${installer.account.name};
    message = "install.mon declares an account this profile does not create";
  } ];
  # The laptop is unknown at build time: carry the live image's storage drivers
  # (Intel VMD, AMD/Intel SATA, eMMC and others), so what installs also boots.
  hardware.enableAllHardware = true;
  boot.loader.systemd-boot.enable = true;
  # Straight to the splash. Hold Space at power-on for older generations.
  boot.loader.timeout = 0;
  boot.loader.efi.canTouchEfiVariables = false;
  boot.initrd.availableKernelModules = [ "xhci_pci" "ahci" "nvme" "usbhid"
    "usb_storage" "sd_mod" "sdhci_pci" "virtio_pci" "virtio_blk" ];
  fileSystems = lib.listToAttrs (map (partition: lib.nameValuePair partition.mount {
    device = "/dev/disk/by-label/${partition.label}";
    fsType = partition.filesystem;
    options = if partition.filesystem == "vfat" then [ "umask=0077" ] else [ "defaults" ];
  }) installer.layout);
  users.users.root.initialHashedPassword = "!";
  zramSwap.enable = true;
  boot.kernelParams = [ "console=tty0" "console=ttyS0,115200n8" "plymouth.ignore-serial-consoles"
    "plymouth.use-simpledrm=1" "quiet" ];
  boot.consoleLogLevel = 3;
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
