# Where the installed desktop spends its boot time.
{ pkgs, common }:
pkgs.testers.runNixOSTest {
  name = "xos-boot-profile";
  nodes.machine = { lib, ... }: {
    imports = [ ./desktop.nix ./laptop-target.nix ];
    _module.args = common;
    virtualisation = { memorySize = 4096; cores = 4; graphics = true; };
    networking.wireless.enable = lib.mkOverride 5 true;
    boot.consoleLogLevel = lib.mkForce 3;
    environment.sessionVariables = { LIBGL_ALWAYS_SOFTWARE = "1"; WLR_RENDERER_ALLOW_SOFTWARE = "1"; };
  };
  testScript = ''
    machine.start()
    machine.wait_for_unit("graphical.target")
    machine.wait_until_succeeds("pgrep -u l quickshell")
    machine.wait_until_succeeds("systemctl list-jobs | grep -q 'No jobs'", timeout=120)
    machine.wait_until_succeeds("runuser -u l -- env XDG_RUNTIME_DIR=/run/user/1000 systemctl --user is-active emacs.service xos-island.service", timeout=120)
    machine.wait_until_succeeds("runuser -u l -- env XDG_RUNTIME_DIR=/run/user/1000 systemctl --user list-jobs | grep -q 'No jobs'", timeout=120)
    for command in (
        "systemd-analyze",
        "systemd-analyze blame | head -45",
        "systemd-analyze critical-chain display-manager.service graphical.target multi-user.target",
        "journalctl -b -o short-monotonic --no-pager | grep -E 'Reached target|Starting|Started|Finished' | tail -200",
        "runuser -u l -- env XDG_RUNTIME_DIR=/run/user/1000 systemd-analyze --user blame | head -20",
        "runuser -u l -- env XDG_RUNTIME_DIR=/run/user/1000 systemd-analyze --user critical-chain",
    ):
        print("PROFILE " + command + "\\n" + machine.succeed(command))
  '';
}
