# The small system on the stick and on the first boot: network, Nix and one
# full-screen Qt window on every screen. No desktop.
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
  # Laptop network and display firmware out of the pinned, compressed set.
  firmware = pkgs.runCommand "xos-laptop-firmware" { passthru.compressFirmware = false; } ''
    from=${pkgs.compressFirmwareZstd pkgs.linux-firmware}/lib/firmware
    to=$out/lib/firmware; mkdir -p $to/intel
    cd $from
    for name in iwlwifi-* rtl_nic rtl_bt rtlwifi rtw88 rtw89 ath10k ath11k ath12k ath9k_htc ar3k qca \
        mediatek mt7* brcm cypress i915 xe amdgpu radeon nvidia; do
      if [ -e "$name" ]; then cp -a "$name" $to/; fi
    done
    cp -a intel/iwlwifi intel/ibt-* $to/intel/
    chmod -R u+w $to
    find $to -xtype l -delete
  '';
  installer = pkgs.writeShellScript "xos-installer-window" ''
    exec ${pkgs.systemd}/bin/systemd-cat -t xos-installer-window ${pkgs.quickshell}/bin/quickshell -p ${screen}/shell.qml
  '';
  # Which screens and drivers were used, for the stick's log.
  report = pkgs.writeShellScript "xos-screen-report" ''
    sleep 3; ${pkgs.hyprland}/bin/hyprctl monitors all | ${pkgs.systemd}/bin/systemd-cat -t xos-screens
  '';
  compositor = pkgs.replaceVars ./kiosk.lua { inherit installer report; };
  session = pkgs.writeShellScriptBin "xos-installer-session" ''
    # A compositor that ends within seconds gets one plain, software-drawn try.
    if [ -e /tmp/xos-basic-screen ]; then
      echo "XOS / using the basic display"
      export WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1
      rm -f /tmp/xos-basic-screen
      exec ${pkgs.cage}/bin/cage -d -s -- ${installer}
    fi
    touch /tmp/xos-basic-screen
    export PATH=${pkgs.hyprland}/bin:$PATH # start-hyprland looks Hyprland up there
    (sleep 20; rm -f /tmp/xos-basic-screen) &
    ${pkgs.hyprland}/bin/start-hyprland --no-nixgl -- --config ${compositor}
    code=$?
    if [ -e /tmp/xos-basic-screen ]; then
      sleep 2
      ${pkgs.hyprland}/bin/start-hyprland --no-nixgl -- --config ${compositor}
      code=$?
    fi
    kill %1 2>/dev/null || true
    tail -n 60 "$XDG_RUNTIME_DIR"/hypr/*/hyprland.log 2>/dev/null
    exit $code
  '';
in {
  options.xos.engine = lib.mkOption { type = lib.types.package; internal = true; default = engine; };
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

    systemd.services.xos-screen-help = {
      description = "Explain why the installer screen could not start";
      conflicts = [ "cage-tty1.service" ];
      serviceConfig = { Type = "oneshot"; StandardOutput = "tty"; TTYPath = "/dev/tty1"; TTYReset = true; };
      script = ''
        ${pkgs.kbd}/bin/chvt 1 || true
        printf '\033[2J\033[H\n  XOS could not open its screen. Please photograph this.\n\n'
        ${pkgs.coreutils}/bin/cat /sys/class/drm/card*/device/uevent 2>/dev/null | ${pkgs.gnugrep}/bin/grep -E 'DRIVER|PCI_ID' || echo '  no display device'
        ${pkgs.systemd}/bin/journalctl -b _UID=1000 + _SYSTEMD_UNIT=cage-tty1.service -n 25 -o cat --no-pager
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

    # The same display path as the full desktop: real drivers, their firmware
    # and a compositor that draws on every graphics chip. A smaller one could
    # not, and left screens on a second chip black.
    hardware.graphics.enable = lib.mkForce true;
    services.cage = {
      enable = true;
      user = "l";
      environment = {
        QT_QUICK_BACKEND = "software";
        QT_QPA_PLATFORM = "wayland";
        XKB_DEFAULT_LAYOUT = "us";
        XCURSOR_SIZE = "24";
        HYPRLAND_NO_SD_NOTIFY = "1";
      };
    };
    # The session's PATH comes from PAM, not from the service.
    environment.systemPackages = [ client ];
    systemd.services.cage-tty1 = {
      serviceConfig = { Restart = "always"; RestartSec = 1; ExecStart = lib.mkForce "${session}/bin/xos-installer-session";
        # Two graphics chips take seconds to appear; an early compositor aborts.
        ExecStartPre = [ "-+${pkgs.systemd}/bin/udevadm settle --timeout=10" ]; };
      unitConfig = { OnFailure = [ "xos-screen-help.service" ]; StartLimitIntervalSec = 300; StartLimitBurst = 6; };
    };
  };
}
