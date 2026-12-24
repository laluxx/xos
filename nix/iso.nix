{ lib, pkgs, modulesPath, manifest, ... }:
let
  readyUnits = [ "systemd-journald" "dbus" "polkit" ]
    ++ lib.optional manifest.desktop (if builtins.elem "personal" manifest.services then "display-manager" else "greetd")
    ++ lib.optional (builtins.elem "network" manifest.services) "NetworkManager"
    ++ lib.optional (builtins.elem "virtualization" manifest.services) "libvirtd";
  splash = pkgs.runCommand "xos-boot-artwork" {
    nativeBuildInputs = [ pkgs.librsvg pkgs.imagemagick ];
  } ''
    mkdir -p $out
    rsvg-convert -w 960 -h 320 ${pkgs.writeText "xos.svg" (builtins.readFile ../assets/xos.svg)} -o banner.png
    magick -size 1024x768 xc:'#0b1018' banner.png -gravity north -geometry +0+24 -composite PNG24:$out/efi.png
    magick $out/efi.png -resize 640x480! PNG24:$out/bios.png
  '';
in {
  imports = [ (modulesPath + "/installer/cd-dvd/installation-cd-minimal.nix") ];
  image.baseName = lib.mkForce "xos-${manifest.profile}-${manifest.version}-${manifest.system}";
  # The upstream installation profile supplies another privileged live account.
  # Keep the explicit XOS live user as the local entry point instead.
  services.getty.autologinUser = lib.mkForce (if builtins.elem "personal" manifest.services then "l" else "xos");
  services.getty.helpLine = lib.mkForce "XOS live session. Use nmtui to configure Wi-Fi. No disk installation is automatic.";
  users.users.nixos.initialHashedPassword = lib.mkForce "!";
  users.users.nixos.extraGroups = lib.mkForce [ ];
  users.users.root.initialHashedPassword = lib.mkForce "!";
  nix.settings.trusted-users = lib.mkForce [ "root" ];
  # Service readiness, not proof of graphical login.
  systemd.services.xos-live-ready = {
    description = "XOS live media readiness";
    wantedBy = [ (if manifest.desktop then "graphical.target" else "multi-user.target") ];
    after = map (name: "${name}.service") readyUnits;
    requires = map (name: "${name}.service") readyUnits;
    serviceConfig = { Type = "oneshot"; RemainAfterExit = true; };
    script = ''
      for unit in ${lib.concatStringsSep " " readyUnits}; do
        ${pkgs.systemd}/bin/systemctl is-active --quiet "$unit.service" || {
          echo "XOS / readiness failed: $unit.service" >&2
          exit 1
        }
      done
      test -r /etc/xos/dependencies.json || exit 1
      echo XOS_LIVE_READY_V1
      if ${pkgs.systemd}/bin/systemd-detect-virt --vm --quiet && test -c /dev/ttyS0; then
        ${pkgs.coreutils}/bin/timeout 3 ${pkgs.runtimeShell} -c 'printf "XOS_LIVE_READY_V1\n" > /dev/ttyS0'
      fi
    '';
  };
  # One readable entry that starts by itself; Options keeps the fallbacks.
  boot.loader.timeout = lib.mkForce 5;
  system.nixos.label = lib.toSentenceCase manifest.profile;
  isoImage = {
    volumeID = "XOS_010";
    appendToMenuLabel = " - try or install";
    makeEfiBootable = true;
    makeUsbBootable = true;
    squashfsCompression = "zstd -Xcompression-level 6 -mem 512M";
    splashImage = "${splash}/bios.png";
    efiSplashImage = "${splash}/efi.png";
    grubTheme = (import ./boot-theme { inherit pkgs; source = ../.; }).grub;
    syslinuxTheme = ''
      MENU TITLE XOS / LIVE PIXEL DESKTOP
      MENU WIDTH 64
      MENU MARGIN 8
      MENU ROWS 8
      MENU VSHIFT 12
      MENU COLOR border 0 #007d92ac #00000000 none
      MENU COLOR title 0 #ff83f5c1 #00000000 none
      MENU COLOR unsel 0 #ffe4edf7 #00000000 none
      MENU COLOR sel 0 #ff0b1018 #ff83f5c1 all
      MENU COLOR timeout 0 #ff9baaff #00000000 none
      MENU COLOR timeout_msg 0 #ff7d92ac #00000000 none
    '';
  };
}
