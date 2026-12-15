{ lib, pkgs, manifest, xosPackages, xosSource, ... }:
let
  enabled = builtins.elem "personal" manifest.services;
  theme = pkgs.runCommand "xos-current-sddm-theme" {} ''
    mkdir -p $out/share/sddm/themes
    cp -r ${xosSource}/personal/sddm $out/share/sddm/themes/impasto
  '';
in {
  config = lib.mkIf enabled {
    time.timeZone = lib.mkForce "Europe/Rome";
    services.displayManager = {
      sddm = {
        enable = true;
        wayland.enable = true;
        theme = "impasto";
        extraPackages = [ pkgs.kdePackages.qtmultimedia ];
        settings = {
          General.GreeterEnvironment = "QML_XHR_ALLOW_FILE_READ=1";
          Theme.FacesDir = "/var/lib/impasto/faces";
        };
      };
      autoLogin = { enable = true; user = "l"; };
      defaultSession = "xos";
      sessionPackages = [ xosPackages.personalSession ];
    };
    users.users.l = {
      isNormalUser = true;
      uid = 1000;
      description = "l";
      hashedPassword = "!";
      extraGroups = [ "wheel" "video" "audio" "networkmanager" ];
      shell = pkgs.bashInteractive;
    };
    environment.systemPackages = [ theme pkgs.networkmanagerapplet ];
    fonts.packages = [ pkgs.inter pkgs.noto-fonts pkgs.noto-fonts-color-emoji
                       pkgs.noto-fonts-cjk-sans pkgs.adwaita-fonts ];
    services.accounts-daemon.enable = true;
    services.power-profiles-daemon.enable = true;
    hardware.bluetooth.enable = builtins.elem "bluetooth" manifest.services;
    services.printing = lib.mkIf (builtins.elem "printing" manifest.services) {
      enable = true;
      startWhenNeeded = true;
      drivers = [ pkgs.gutenprint ];
    };
    services.avahi = lib.mkIf (builtins.elem "printing" manifest.services) {
      enable = true;
      nssmdns4 = true;
      openFirewall = true;
    };
    services.logind.settings.Login.HandlePowerKey = "ignore";
    boot.kernelModules = [ "i2c-dev" "uinput" ];
    services.udev.extraRules = ''
      KERNEL=="uinput", SUBSYSTEM=="misc", TAG+="uaccess", OPTIONS+="static_node=uinput"
    '';
    systemd.tmpfiles.rules = [ "d /var/lib/impasto/faces 0755 root root -" ];
    systemd.user.services.emacs = {
      description = "Current Emacs daemon";
      wantedBy = [ "graphical-session.target" ];
      after = [ "graphical-session-pre.target" ];
      partOf = [ "graphical-session.target" ];
      path = xosPackages.runtime;
      serviceConfig = {
        Type = "notify";
        ExecStart = "${pkgs.emacs-pgtk}/bin/emacs --fg-daemon";
        Restart = "on-failure";
        RestartSec = 3;
      };
    };
    systemd.user.services.xos-wallpaper = {
      description = "Restore the current wallpaper";
      wantedBy = [ "graphical-session.target" ];
      partOf = [ "graphical-session.target" ];
      serviceConfig = {
        ExecStart = "${pkgs.awww}/bin/awww-daemon";
        Restart = "on-failure";
      };
    };
    systemd.user.services.xos-island = {
      description = "XOS current desktop island";
      wantedBy = [ "graphical-session.target" ];
      after = [ "xos-wallpaper.service" ];
      wants = [ "xos-wallpaper.service" ];
      partOf = [ "graphical-session.target" ];
      path = xosPackages.runtime;
      serviceConfig = {
        ExecStartPre = "${pkgs.runtimeShell} %h/.config/hypr/scripts/restore-wallpaper.sh";
        ExecStart = "${pkgs.quickshell}/bin/quickshell -p %h/.config/quickshell/shell.qml";
        Restart = "on-failure";
        RestartSec = 2;
      };
    };
    security.pam.services.quickshell = {};
  };
}
