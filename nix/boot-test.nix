{ pkgs, common }:
let
  personal = builtins.elem "personal" common.manifest.services;
  user = if personal then "l" else "xos";
in
pkgs.testers.runNixOSTest {
  name = "xos-desktop-boot";
  nodes.machine = { ... }: {
    imports = [ ./desktop.nix ];
    _module.args = common;
    virtualisation = { memorySize = 4096; cores = 2; graphics = true; };
    environment.sessionVariables = { LIBGL_ALWAYS_SOFTWARE = "1"; WLR_RENDERER_ALLOW_SOFTWARE = "1"; };
  };
  testScript = ''
    start_all()
    machine.wait_for_unit("${if personal then "display-manager" else "greetd"}.service")
    machine.wait_for_unit("NetworkManager.service")
    machine.wait_for_unit("systemd-journald.service")
    machine.succeed("journalctl --boot --no-pager -n 10")
    machine.succeed("systemctl is-active dbus.service polkit.service")
    machine.succeed("test -d /var/log/journal")
    machine.wait_until_succeeds("pgrep -u ${user} Hyprland")
    machine.wait_until_succeeds("pgrep -u ${user} quickshell")
    machine.wait_until_succeeds("su ${user} -c 'XDG_RUNTIME_DIR=/run/user/1000 hyprctl -i 0 -j layers' | grep ${if personal then "impasto-bar" else "xos-bar"}")
    machine.succeed("test -r /etc/xos/dependencies.json")
    ${if personal then ''
    machine.wait_until_succeeds("su l -c 'XDG_RUNTIME_DIR=/run/user/1000 systemctl --user is-active xos-island.service emacs.service'")
    machine.succeed("su l -c 'XDG_RUNTIME_DIR=/run/user/1000 awww query' | grep gradient.jpg")
    machine.succeed("su l -c 'XDG_RUNTIME_DIR=/run/user/1000 emacsclient --eval custom-enabled-themes' | grep kaolin-galaxy")
    '' else ''
    machine.wait_until_succeeds("pgrep -u xos kitty")
    machine.succeed("su xos -c 'emacs --batch -Q --load /home/xos/.config/emacs/init.el --eval \"(unless (featurep (quote xos-init)) (kill-emacs 1))\"'")
    ''}
    machine.screenshot("xos-desktop")
  '';
}
