{ lib, pkgs, manifest, xosPackages, xosSource, xosPkgs, ... }:
{
  nixpkgs.pkgs = lib.mkForce xosPkgs;
  networking.hostName = "xos";
  system.stateVersion = "26.11";
  system.nixos.distroName = "XOS";
  system.nixos.distroId = "xos";
  system.nixos.variant_id = "pixel";
  time.timeZone = "UTC";
  i18n.defaultLocale = "en_US.UTF-8";
  nix.settings.experimental-features = [ "nix-command" "flakes" ];
  documentation.enable = false;

  programs.hyprland = { enable = true; withUWSM = false; };
  programs.fish.enable = true;
  hardware.graphics.enable = true;
  services.dbus.enable = true;
  security.polkit.enable = true;
  security.rtkit.enable = true;
  services.pipewire = { enable = true; alsa.enable = true; pulse.enable = true; };
  networking.networkmanager.enable = true;
  services.openssh.enable = lib.mkForce false;
  services.greetd = {
    enable = true;
    settings = {
      initial_session = { command = "${xosPackages.session}/bin/xos-session"; user = "xos"; };
      default_session = {
        command = "${pkgs.tuigreet}/bin/tuigreet --cmd ${xosPackages.session}/bin/xos-session";
        user = "greeter";
      };
    };
  };
  users.users.xos = {
    isNormalUser = true;
    uid = 1000;
    description = "XOS live playground";
    hashedPassword = "!";
    extraGroups = [ "wheel" "video" "audio" "networkmanager" ];
  };
  security.sudo.wheelNeedsPassword = false;
  environment.systemPackages = xosPackages.runtime ++ [ xosPackages.cli ];
  fonts.packages = [ pkgs.nerd-fonts.jetbrains-mono pkgs.maple-mono.NF ];
  environment.etc = {
    "xos/source".source = xosSource;
    "xos/imports".source = xosSource + "/imports";
    "xos/dependencies.json".source = xosSource + "/dependencies.json";
  };
  systemd.tmpfiles.rules = [
    "d /home/xos/.config 0755 xos users -"
    "d /home/xos/.config/kitty 0755 xos users -"
    "L+ /home/xos/.config/kitty/kitty.conf - xos users - ${xosPackages.assets}/kitty.conf"
    "L+ /home/xos/.config/emacs - xos users - ${xosPackages.assets}/emacs"
  ] ++ map (name: "L+ /home/xos/.config/${name} - xos users - ${xosSource}/imports/${name}")
    [ "btop" "cava" "fuzzel" "mpv" "yazi" ];
  environment.etc.issue.text = ''
    X   X  OOO   SSSS
     X X  O   O S
      X   O   O  SSS
     X X  O   O     S
    X   X  OOO  SSSS
    XOS ${manifest.version} / live pixel desktop
  '';
}
