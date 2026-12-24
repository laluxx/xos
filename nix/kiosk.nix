# The small system on the stick and on the first boot: network, Nix and one
# full-screen Qt window. No desktop, no compositor stack, no GPU drivers.
{ lib, pkgs, config, manifest, xosPkgs, ... }:
let
  root = ../.;
  # Only the engine and its declaration; not the desktop snapshot.
  engine = lib.fileset.toSource {
    inherit root;
    fileset = lib.fileset.unions [
      (lib.fileset.fileFilter (file: file.hasExt "py") ../xos)
      ../XOS ../install.mon ../installer.json ../installer.lock.json
    ];
  };
  theme = import ./boot-theme { inherit pkgs; source = root; };
  client = pkgs.writeShellScriptBin "xos-laptop-client" ''
    export PYTHONPATH=${engine} PYTHONDONTWRITEBYTECODE=1
    exec ${pkgs.python3}/bin/python3 -m xos.laptop client
  '';
  screen = pkgs.runCommand "xos-installer-screen" { } ''
    mkdir $out
    cp ${../desktop/installer}/*.qml $out/
    cp ${../desktop/personal/ProgressEdge.qml} $out/ProgressEdge.qml
    cp ${../desktop/personal/ProgressBadge.qml} $out/ProgressBadge.qml
    cp ${theme.background}/background.png ${theme.grub}/wordmark.png $out/
  '';
  # Laptop network firmware out of the pinned, compressed set.
  firmware = pkgs.runCommand "xos-laptop-firmware" { passthru.compressFirmware = false; } ''
    from=${pkgs.compressFirmwareZstd pkgs.linux-firmware}/lib/firmware
    to=$out/lib/firmware; mkdir -p $to/intel
    cd $from
    for name in iwlwifi-* rtl_nic rtl_bt rtlwifi rtw88 rtw89 ath10k ath11k ath12k ath9k_htc ar3k qca \
        mediatek mt7* brcm cypress; do
      if [ -e "$name" ]; then cp -a "$name" $to/; fi
    done
    cp -a intel/iwlwifi intel/ibt-* $to/intel/
    chmod -R u+w $to
    find $to -xtype l -delete
  '';
in {
  options.xos.engine = lib.mkOption { type = lib.types.package; internal = true; default = engine; };
  options.xos.firmwareGraphics = lib.mkOption { type = lib.types.bool; internal = true; default = true;
    description = "Keep the picture the firmware set up instead of loading a graphics driver."; };
  config = {
    nixpkgs.pkgs = lib.mkForce xosPkgs;
    networking.hostName = "xos";
    system.stateVersion = "26.11";
    system.nixos.distroName = "XOS";
    system.nixos.distroId = "xos";
    system.nixos.variant_id = manifest.profile;
    time.timeZone = "Europe/Rome";
    i18n.defaultLocale = "en_US.UTF-8";
    i18n.supportedLocales = [ "en_US.UTF-8/UTF-8" ];
    nix.settings.experimental-features = [ "nix-command" "flakes" ];

    documentation.enable = false;
    nixpkgs.flake = { setNixPath = false; setFlakeRegistry = false; };
    environment.defaultPackages = lib.mkForce [ ];
    programs.nano.enable = false;
    programs.command-not-found.enable = false;
    services.lvm.enable = false;
    boot.bcache.enable = false;
    boot.enableContainers = false;
    fonts.enableDefaultPackages = false;
    fonts.packages = [ pkgs.inter pkgs.jetbrains-mono ];

    networking.networkmanager = { enable = true; plugins = lib.mkForce [ ]; };
    networking.modemmanager.enable = false;
    hardware.wirelessRegulatoryDatabase = true;
    hardware.enableRedistributableFirmware = lib.mkForce false;
    hardware.firmware = [ firmware ];
    hardware.enableAllHardware = true;

    # One screen from the logo to the installer. A graphics driver would take
    # the display over halfway, and one that fails (missing firmware, an
    # unknown card) leaves it black. Everything here is drawn in software, so
    # simpledrm on the firmware's picture is enough on every laptop.
    # vga= gives legacy BIOS starts a picture too; UEFI ignores it.
    boot.kernelParams = lib.mkIf config.xos.firmwareGraphics [ "nomodeset" "vga=791" ];
    systemd.services.xos-screen-help = {
      description = "Explain why the installer screen could not start";
      conflicts = [ "cage-tty1.service" ];
      serviceConfig = { Type = "oneshot"; StandardOutput = "tty"; TTYPath = "/dev/tty1"; TTYReset = true; };
      script = ''
        ${pkgs.kbd}/bin/chvt 1 || true
        printf '\033[2J\033[H\n  XOS could not open its screen. Please photograph this.\n\n'
        ${pkgs.coreutils}/bin/cat /sys/class/drm/card*/device/uevent 2>/dev/null | ${pkgs.gnugrep}/bin/grep -E 'DRIVER|PCI_ID' || echo '  no display device'
        ${pkgs.systemd}/bin/journalctl -b -u cage-tty1 -n 25 -o cat --no-pager
      '';
    };
    boot.plymouth = { enable = true; theme = "xos"; themePackages = [ theme.splash ]; };
    users.users.l = {
      isNormalUser = true;
      uid = 1000;
      description = "l";
      initialHashedPassword = "!";
      extraGroups = [ "wheel" "video" "xos-installer" ];
    };
    users.groups.xos-installer.gid = 1000;
    users.users.root.initialHashedPassword = lib.mkForce "!";
    services.openssh.enable = lib.mkForce false;

    # Everything is drawn in software: the same path on every GPU, and no Mesa.
    hardware.graphics.enable = lib.mkForce false;
    services.cage = {
      enable = true;
      user = "l";
      extraArguments = [ "-d" "-s" ];
      program = "${pkgs.quickshell}/bin/quickshell -p ${screen}/shell.qml";
      environment = {
        WLR_RENDERER = "pixman";
        WLR_LIBINPUT_NO_DEVICES = "1";
        QT_QUICK_BACKEND = "software";
        QT_QPA_PLATFORM = "wayland";
        XKB_DEFAULT_LAYOUT = "us";
        XCURSOR_SIZE = "24";
      };
    };
    # The session's PATH comes from PAM, not from the service.
    environment.systemPackages = [ client ];
    systemd.services.cage-tty1 = {
      serviceConfig = { Restart = "always"; RestartSec = 1; };
      unitConfig = { OnFailure = [ "xos-screen-help.service" ]; StartLimitIntervalSec = 60; StartLimitBurst = 6; };
    };
  };
}
