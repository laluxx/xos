# Virtual machines only: copy the installer's log to the serial port for tests.
# A laptop must never have a serial console. It slows every message down and
# hides errors and the rescue prompt from the screen.
{ pkgs, ... }:
{
  systemd.services.xos-serial-log = {
    wantedBy = [ "multi-user.target" ];
    after = [ "systemd-journald.service" ];
    unitConfig = { ConditionVirtualization = "vm"; ConditionPathExists = "/dev/ttyS0"; };
    serviceConfig.Restart = "on-failure";
    script = "exec ${pkgs.systemd}/bin/journalctl -b -f -n all -o cat -u xos-laptop-installer -u xos-first-boot > /dev/ttyS0";
  };
}
