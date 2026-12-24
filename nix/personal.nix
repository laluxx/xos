{ lib, pkgs, manifest, xosPackages, xosSource, ... }:
let
  enabled = builtins.elem "personal" manifest.services;
  systemAssets = import ./personal-system.nix { inherit pkgs; source = xosSource; };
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
      initialHashedPassword = "!";
      extraGroups = [ "wheel" "video" "audio" "networkmanager" ];
      shell = pkgs.bashInteractive;
    };
    environment.systemPackages = [ theme pkgs.networkmanagerapplet systemAssets.avatar systemAssets.avatarPolicy ];
    boot.plymouth = { enable = true; theme = "xos"; themePackages = [ systemAssets.splash ]; };
    fonts.packages = [ pkgs.inter pkgs.noto-fonts pkgs.noto-fonts-color-emoji
                       pkgs.noto-fonts-cjk-sans pkgs.adwaita-fonts ];
    services.accounts-daemon.enable = true;
    services.dbus.implementation = "broker";
    programs.dconf.enable = true;
    systemd.oomd.enable = true;
    virtualisation.docker = lib.mkIf (builtins.elem "containers" manifest.services) {
      enable = true;
      # Started by the first docker command. At boot it only delayed the desktop.
      enableOnBoot = false;
    };
    virtualisation.libvirtd = lib.mkIf (builtins.elem "virtualization" manifest.services) {
      enable = true;
      onBoot = "ignore";
      onShutdown = "shutdown";
    };
    systemd.services.anydesk = lib.mkIf (builtins.elem "remote-access" manifest.services) {
      description = "Current remote-support daemon";
      wantedBy = [ "multi-user.target" ];
      requires = [ "network.target" ];
      after = [ "systemd-user-sessions.service" ];
      serviceConfig = {
        Type = "simple";
        ExecStart = "${xosPackages.remote}/bin/anydesk --service";
        PIDFile = "/run/anydesk.pid";
        KillMode = "mixed";
        TimeoutStopSec = 30;
        LimitNOFILE = 100000;
      };
    };
    # The desktop does not need the network to appear.
    systemd.services.NetworkManager-wait-online.enable = false;
    services.udisks2.enable = true;
    systemd.services.udisks2 = {
      overrideStrategy = "asDropin";
      wantedBy = [ "multi-user.target" ];
    };
    services.gvfs.enable = true;
    services.gnome.gnome-keyring.enable = true;
    services.resolved.enable = true;
    networking.networkmanager.dns = "systemd-resolved";
    services.timesyncd.enable = lib.mkDefault true;
    xdg.portal = {
      enable = true;
      extraPortals = [ pkgs.xdg-desktop-portal-gtk ];
      config.common.default = [ "hyprland" "gtk" ];
    };
    systemd.user.services.xdg-user-dirs = {
      description = "Initialize current XDG user folders";
      # The session seeds captured defaults before starting this target.
      wantedBy = [ "graphical-session.target" ];
      after = [ "graphical-session-pre.target" ];
      before = [ "xos-island.service" ];
      partOf = [ "graphical-session.target" ];
      serviceConfig = { Type = "oneshot"; RemainAfterExit = true; ExecStart = "${pkgs.xdg-user-dirs}/bin/xdg-user-dirs-update"; };
    };
    services.power-profiles-daemon.enable = true;
    hardware.bluetooth = {
      enable = builtins.elem "bluetooth" manifest.services;
      powerOnBoot = true;
    };
    # Without the regulatory database most 5 GHz channels stay hidden.
    hardware.wirelessRegulatoryDatabase = true;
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
        ExecStart = "${xosPackages.editor}/bin/emacs --fg-daemon";
        # Thousands of files to load: let the bar and the pointer go first.
        Nice = 5;
        IOSchedulingClass = "best-effort";
        IOSchedulingPriority = 6;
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
      # The launcher starts what the terminal can start: every installed program.
      path = xosPackages.runtime ++ [ xosPackages.laptopClient "/run/wrappers" "/etc/profiles/per-user/l" "/run/current-system/sw" ];
      serviceConfig = {
        ExecStartPre = "${pkgs.runtimeShell} %h/.config/hypr/scripts/restore-wallpaper.sh";
        ExecStart = "${xosPackages.shell}/bin/quickshell -p %h/.config/quickshell/shell.qml";
        # Applications opened from the island stay open when the island restarts.
        KillMode = "process";
        Restart = "on-failure";
        RestartSec = 2;
      };
    };
    security.pam.services.quickshell = {};
  };
}
