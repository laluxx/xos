# What every installed XOS disk shares: the small first system and the desktop.
{ lib, config, ... }:
let
  # Emitted from install.mon: the engine formats exactly what this system mounts.
  installer = builtins.fromJSON (builtins.readFile ../installer.json);
in {
  assertions = [ {
    assertion = config.users.users ? ${installer.account.name};
    message = "install.mon declares an account this profile does not create";
  } ];
  # The laptop is unknown at build time: carry the live image's storage drivers
  # (Intel VMD, AMD/Intel SATA, eMMC and others), so what installs also boots.
  hardware.enableAllHardware = true;
  boot.loader.systemd-boot.enable = true;
  # Straight to the splash. Hold Space at power-on for older generations.
  boot.loader.timeout = 0;
  boot.loader.efi.canTouchEfiVariables = false;
  boot.initrd.availableKernelModules = [ "xhci_pci" "ahci" "nvme" "usbhid"
    "usb_storage" "sd_mod" "sdhci_pci" "virtio_pci" "virtio_blk" ];
  fileSystems = lib.listToAttrs (map (partition: lib.nameValuePair partition.mount {
    device = "/dev/disk/by-label/${partition.label}";
    fsType = partition.filesystem;
    options = if partition.filesystem == "vfat" then [ "umask=0077" ] else [ "defaults" ];
  }) installer.layout);
  users.users.root.initialHashedPassword = "!";
  zramSwap.enable = true;
  boot.kernelParams = [ "console=tty0" "console=ttyS0,115200n8" "plymouth.ignore-serial-consoles"
    "plymouth.use-simpledrm=1" "quiet" ];
  boot.consoleLogLevel = 3;
}
