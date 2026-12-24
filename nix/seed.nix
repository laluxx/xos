# The small installed system. It exists to become the desktop.
{ pkgs, config, ... }:
{
  imports = [ ./disk.nix ./kiosk.nix ./vm-serial.nix ];
  systemd.services.xos-first-boot = {
    description = "Download the locked XOS desktop and switch to it";
    wantedBy = [ "multi-user.target" ];
    wants = [ "NetworkManager.service" ];
    after = [ "NetworkManager.service" ];
    unitConfig.ConditionPathExists = "/var/lib/xos/pending.json";
    path = [ pkgs.python3 pkgs.coreutils pkgs.systemd pkgs.nix pkgs.networkmanager pkgs.util-linux ];
    environment = { PYTHONPATH = "${config.xos.engine}"; PYTHONDONTWRITEBYTECODE = "1"; };
    serviceConfig = {
      ExecStart = "${pkgs.python3}/bin/python3 -B -m xos.firstboot";
      RuntimeDirectory = "xos-installer";
      RuntimeDirectoryMode = "0755";
      RuntimeDirectoryPreserve = "yes";
      Restart = "on-failure";
      RestartSec = 15;
    };
  };
}
