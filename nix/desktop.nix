{ lib, pkgs, manifest, xosPackages, xosSource, xosPkgs, ... }:
let
  desktop = manifest.desktop;
  audio = builtins.elem "audio" manifest.services;
  network = builtins.elem "network" manifest.services;
  personal = builtins.elem "personal" manifest.services;
in {
  imports = [ ./personal.nix ];
  nixpkgs.pkgs = lib.mkForce xosPkgs;
  networking.hostName = "xos";
  system.stateVersion = "26.11";
  system.nixos.distroName = "XOS";
  system.nixos.distroId = "xos";
  system.nixos.variant_id = manifest.profile;
  time.timeZone = "UTC";
  i18n.defaultLocale = "en_US.UTF-8";
  nix.settings.experimental-features = [ "nix-command" "flakes" ];
  documentation.enable = false;

  programs.hyprland = { enable = desktop; withUWSM = false; };
  programs.fish.enable = true;
  hardware.graphics.enable = desktop;
  hardware.enableRedistributableFirmware = true;
  services.upower.enable = desktop;
  services.fwupd.enable = desktop;
  services.journald.settings.Journal = {
    Storage = "persistent";
    SystemMaxUse = "256M";
    RuntimeMaxUse = "64M";
    SystemKeepFree = "1G";
  };
  # The firewall remains enabled; Personal declares its own daemon bundle.
  networking.firewall.enable = true;
  services.dbus.enable = true;
  security.polkit.enable = true;
  security.rtkit.enable = audio;
  services.pipewire = { enable = audio; alsa.enable = audio; pulse.enable = audio; };
  networking.networkmanager.enable = network;
  services.openssh.enable = lib.mkForce false;
  services.greetd = {
    enable = desktop && !personal;
    settings = {
      initial_session = { command = "${xosPackages.session}/bin/xos-session"; user = "xos"; };
      default_session = {
        command = "${pkgs.tuigreet}/bin/tuigreet --cmd ${xosPackages.session}/bin/xos-session";
        user = "greeter";
      };
    };
  };
  users.users.xos = lib.mkIf (!personal) {
    isNormalUser = true;
    uid = 1000;
    description = "XOS live playground";
    hashedPassword = "!";
    extraGroups = [ "wheel" "video" "audio" "networkmanager" ];
  };
  security.sudo.wheelNeedsPassword = false;
  environment.systemPackages = xosPackages.runtime ++ [ xosPackages.cli ]
    ++ lib.optional personal xosPackages.laptopClient;
  fonts.fontconfig.enable = desktop;
  fonts.packages = lib.optionals desktop [ pkgs.nerd-fonts.jetbrains-mono pkgs.maple-mono.NF ];
  environment.etc = {
    "xos/source".source = xosSource;
    "xos/imports".source = xosSource + "/imports";
    "xos/dependencies.json".source = xosSource + "/dependencies.json";
  };
  systemd.tmpfiles.rules = lib.optionals (desktop && !personal) ([
    "d /home/xos/.config 0755 xos users -"
    "d /home/xos/.config/kitty 0755 xos users -"
    "L+ /home/xos/.config/kitty/kitty.conf - xos users - ${xosPackages.assets}/kitty.conf"
    "L+ /home/xos/.config/emacs - xos users - ${xosPackages.assets}/emacs"
  ] ++ map (name: "L+ /home/xos/.config/${name} - xos users - ${xosSource}/imports/${name}")
    [ "btop" "cava" "fuzzel" "mpv" "yazi" ]);
  environment.etc.issue.text = ''
    X   X  OOO   SSSS
     X X  O   O S
      X   O   O  SSS
     X X  O   O     S
    X   X  OOO  SSSS
    XOS ${manifest.version} / ${manifest.profile}
  '';
}
