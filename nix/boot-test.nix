{ pkgs, common }:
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
    machine.wait_for_unit("greetd.service")
    machine.wait_until_succeeds("pgrep -u xos Hyprland")
    machine.wait_until_succeeds("pgrep -u xos quickshell")
    machine.wait_until_succeeds("pgrep -u xos kitty")
    machine.wait_until_succeeds("su xos -c 'XDG_RUNTIME_DIR=/run/user/1000 hyprctl -i 0 -j layers' | grep xos-bar")
    machine.succeed("test -r /etc/xos/dependencies.json")
    machine.succeed("su xos -c 'emacs --batch -Q --load /home/xos/.config/emacs/init.el --eval \"(unless (featurep (quote xos-init)) (kill-emacs 1))\"'")
    machine.screenshot("xos-desktop")
  '';
}
