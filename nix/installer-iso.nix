{ lib, pkgs, config, modulesPath, seed, seedModules, desktop, manifest, ... }:
let
  payload = import ./payload.nix { inherit pkgs lib seed desktop; };
  # Every driver the installed system has while it looks for its disk.
  drivers = pkgs.runCommand "xos-boot-drivers" { } ''
    find ${seedModules} -name '*.ko*' -printf '%f\n' | sed 's/\.ko.*//; s/-/_/g' | sort -u > $out
    cat ${seedModules}/lib/modules/*/modules.builtin 2>/dev/null | sed 's|.*/||; s/\.ko.*//; s/-/_/g' >> $out || true
    test "$(grep -cxE 'vmd|nvme|ahci|mmc_block|sdhci_acpi' $out)" -ge 5
  '';
  bios = pkgs.runCommand "xos-bios-background.png" { nativeBuildInputs = [ pkgs.imagemagick ]; } ''
    magick ${(import ./boot-theme { inherit pkgs; source = ../.; }).background}/background.png -resize 640x480! PNG24:$out
  '';
in {
  imports = [ (modulesPath + "/installer/cd-dvd/iso-image.nix") ./kiosk.nix ./vm-serial.nix ./recorder.nix ];
  image.baseName = lib.mkForce "xos-${manifest.profile}-${manifest.version}-${manifest.system}";
  boot.loader.timeout = lib.mkForce 2;
  system.nixos.label = lib.toSentenceCase manifest.profile;
  isoImage = {
    volumeID = "XOS_010";
    appendToMenuLabel = " - install";
    makeEfiBootable = true;
    makeUsbBootable = true;
    squashfsCompression = "zstd -Xcompression-level 15 -mem 512M";
    splashImage = bios;
    grubTheme = (import ./boot-theme { inherit pkgs; source = ../.; }).grub;
    syslinuxTheme = ''
      MENU TITLE XOS
      MENU COLOR title 0 #ffcba6f7 #00000000 none
      MENU COLOR border 0 #00000000 #00000000 none
      MENU COLOR unsel 0 #ffcdd6f4 #00000000 none
      MENU COLOR sel 0 #ff11111b #ffcba6f7 all
    '';
    storeContents = [ seed ];
    contents = [ { source = payload; target = "/xos-payload"; } ];
  };
  environment.etc."xos/live-installer.json".text = builtins.toJSON {
    system = "${seed}";
    # A plain string: the ISO must not contain the desktop itself.
    desktop = builtins.unsafeDiscardStringContext "${desktop}";
    payload = "/iso/xos-payload";
    drivers = "${drivers}";
    profile = manifest.profile;
  };
  boot.supportedFilesystems = [ "ext4" "vfat" ];
  # No splash: a start that stops must show where, in plain text.
  boot.plymouth.enable = lib.mkForce false;
  boot.kernelParams = [ "console=tty0" "systemd.show_status=true" ];
  boot.consoleLogLevel = 4;
  systemd.services.xos-laptop-installer = {
    description = "XOS installer";
    wantedBy = [ "multi-user.target" ];
    wants = [ "systemd-udev-settle.service" "nix-daemon.socket" "NetworkManager.service" ];
    after = [ "systemd-udev-settle.service" "nix-daemon.socket" "NetworkManager.service" ];
    path = [ pkgs.python3 pkgs.openssl pkgs.util-linux pkgs.coreutils pkgs.systemd pkgs.networkmanager
             pkgs.dosfstools pkgs.e2fsprogs pkgs.shadow pkgs.nixos-install pkgs.nix pkgs.efibootmgr ];
    environment = { PYTHONPATH = "${config.xos.engine}"; PYTHONDONTWRITEBYTECODE = "1"; };
    serviceConfig = {
      ExecStart = "${pkgs.python3}/bin/python3 -B -m xos.laptop serve";
      RuntimeDirectory = "xos-installer";
      RuntimeDirectoryMode = "0755";
      RuntimeDirectoryPreserve = "yes";
      TimeoutStopSec = "30s";
    };
  };
  systemd.services.xos-live-ready = {
    description = "XOS installer readiness";
    wantedBy = [ "graphical.target" ];
    after = [ "cage-tty1.service" "NetworkManager.service" "xos-laptop-installer.service" ];
    requires = [ "cage-tty1.service" "NetworkManager.service" "xos-laptop-installer.service" ];
    serviceConfig = { Type = "oneshot"; RemainAfterExit = true; };
    script = ''
      for attempt in $(seq 60); do
        if test -s /run/xos-installer/laptop.json; then break; fi
        sleep 0.5
      done
      test -s /run/xos-installer/laptop.json
      # The compositor's unit is active even without a display; the window is not.
      for attempt in $(seq 120); do
        if drawn=$(${pkgs.systemd}/bin/journalctl -b -q -g 'Configuration Loaded' -n 1 --no-pager) && test -n "$drawn"; then break; fi
        sleep 0.5
      done
      test -n "$drawn"
      if ${pkgs.systemd}/bin/systemd-detect-virt --vm --quiet && test -c /dev/ttyS0; then
        ${pkgs.coreutils}/bin/timeout 3 ${pkgs.runtimeShell} -c 'printf "\nXOS_LIVE_READY_V1\n" > /dev/ttyS0'
      fi
    '';
  };
}
