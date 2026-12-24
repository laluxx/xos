{ lib, pkgs, target, manifest, xosSource, ... }:
{
  config = lib.mkIf (builtins.elem "personal" manifest.services) {
    isoImage.storeContents = [ target ];
    environment.etc."xos/live-installer.json".text = builtins.toJSON { system = "${target}"; profile = manifest.profile; };
    users.groups.xos-installer.gid = 1000;
    users.users.l.extraGroups = [ "xos-installer" ];
    boot.supportedFilesystems = [ "ext4" "vfat" ];
    # Kernel errors reach the screen as well as the test serial port, and the
    # serial port does not switch the splash off.
    boot.kernelParams = [ "console=tty0" "console=ttyS0,115200n8" "plymouth.ignore-serial-consoles"
    "plymouth.use-simpledrm=1" "quiet" ];
    boot.consoleLogLevel = 3;
    # The live root is temporary and may have no TPM. Generate an encrypted
    # credential using a fresh RAM-resident host key; the installed target
    # retains libvirt's normal persistent/TPM policy. No key enters the ISO.
    systemd.services.virt-secret-init-encryption = lib.mkIf (builtins.elem "virtualization" manifest.services) {
      overrideStrategy = "asDropin";
      serviceConfig = {
        StateDirectory = "libvirt/secrets";
        UMask = "0077";
        ExecStart = [ "" "${pkgs.writeShellScript "xos-live-virt-secret" ''
          set -euo pipefail
          ${pkgs.coreutils}/bin/dd if=/dev/random status=none bs=32 count=1 iflag=fullblock | \
            ${pkgs.systemd}/bin/systemd-creds encrypt --with-key=host --name=secrets-encryption-key - \
              /var/lib/libvirt/secrets/secrets-encryption-key
        ''}" ];
      };
    };
    systemd.services.xos-laptop-installer = {
      description = "XOS offline island installer";
      wantedBy = [ "multi-user.target" ];
      wants = [ "systemd-udev-settle.service" "nix-daemon.socket" ];
      after = [ "systemd-udev-settle.service" "nix-daemon.socket" ];
      path = [ pkgs.python3 pkgs.openssl pkgs.util-linux pkgs.coreutils pkgs.systemd
               pkgs.dosfstools pkgs.e2fsprogs pkgs.shadow pkgs.nixos-install pkgs.nix pkgs.efibootmgr ];
      environment = { PYTHONPATH = "${xosSource}"; PYTHONDONTWRITEBYTECODE = "1"; };
      serviceConfig = {
        ExecStart = "${pkgs.python3}/bin/python3 -B -m xos.laptop serve";
        RuntimeDirectory = "xos-installer";
        RuntimeDirectoryMode = "0755";
        RuntimeDirectoryPreserve = "yes";
        StandardOutput = "journal+console";
        StandardError = "journal+console";
        TimeoutStopSec = "30s";
      };
    };
  };
}
