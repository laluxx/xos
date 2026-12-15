# Only referenced by install-lab-* outputs; never imported by a release ISO.
{ config, lib, pkgs, target, manifest, ... }:
{
  image.baseName = lib.mkOverride 40 "xos-install-lab-${manifest.profile}";
  isoImage.storeContents = [ target ];
  zramSwap.enable = lib.mkForce false;
  boot.kernelModules = [ "qemu_fw_cfg" ];
  boot.kernelParams = [ "console=ttyS0,115200n8" ];
  boot.loader.timeout = lib.mkForce 2;
  systemd.services.xos-install-lab = {
    description = "XOS disposable installation laboratory";
    wantedBy = [ "multi-user.target" ];
    after = [ "systemd-udev-settle.service" "nix-daemon.socket" ];
    wants = [ "systemd-udev-settle.service" "nix-daemon.socket" ];
    unitConfig.ConditionPathExists = "/sys/firmware/qemu_fw_cfg/by_name/opt/xos/install-lab/raw";
    path = [ pkgs.coreutils pkgs.util-linux pkgs.gawk pkgs.e2fsprogs pkgs.systemd pkgs.nixos-install config.nix.package ];
    serviceConfig = { Type = "oneshot"; StandardOutput = "journal+console"; StandardError = "journal+console"; ExecStopPost = "${pkgs.runtimeShell} ${./lab-failure.sh}"; TimeoutStartSec = "20min"; };
    script = ''
      ${pkgs.runtimeShell} ${./install-lab.sh} ${target} ${./lab-inventory.sh}
    '';
  };
}
