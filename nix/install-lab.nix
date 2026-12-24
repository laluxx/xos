# Only referenced by install-lab-* outputs; never imported by a release ISO.
{ config, lib, pkgs, target, manifest, xosSource, ... }:
let
  progress = pkgs.writeShellScriptBin "xos-install-progress" ''
    exec ${pkgs.python3}/bin/python3 ${xosSource}/xos/install_progress.py /run/xos-installer/progress.json "$@" 1
  '';
  complete = pkgs.writeShellScriptBin "xos-install-complete" ''
    exec ${pkgs.bash}/bin/bash ${./install-completion.sh} "$@"
  '';
in
{
  image.baseName = lib.mkOverride 40 "xos-install-lab-${manifest.profile}";
  isoImage.storeContents = [ target ];
  environment.sessionVariables.XOS_SILENT_INSTALL = "1";
  environment.etc."xos/install-policy.json".source = xosSource + "/installer.json";
  # The lab requires one whole disk; avoid creating an extra swap block device.
  zramSwap.enable = lib.mkForce false;
  boot.kernelModules = [ "qemu_fw_cfg" ];
  boot.kernelParams = [ "console=ttyS0,115200n8" ];
  boot.loader.timeout = lib.mkOverride 40 2;
  systemd.services.xos-install-lab = {
    description = "XOS disposable installation laboratory";
    wantedBy = [ "multi-user.target" ];
    after = [ "systemd-udev-settle.service" "nix-daemon.socket" ];
    wants = [ "systemd-udev-settle.service" "nix-daemon.socket" ];
    unitConfig.ConditionPathExists = "/sys/firmware/qemu_fw_cfg/by_name/opt/xos/install-lab/raw";
    path = [ progress complete pkgs.coreutils pkgs.util-linux pkgs.gawk pkgs.e2fsprogs pkgs.systemd pkgs.nixos-install config.nix.package ];
    serviceConfig = { Type = "oneshot"; RuntimeDirectory = "xos-installer"; RuntimeDirectoryMode = "0755"; RuntimeDirectoryPreserve = "yes"; StandardOutput = "journal+console"; StandardError = "journal+console"; ExecStopPost = "${pkgs.runtimeShell} ${./lab-failure.sh}"; TimeoutStartSec = "20min"; };
    script = ''
      ${pkgs.runtimeShell} ${./install-lab.sh} ${target} ${./lab-inventory.sh}
    '';
  };
}
