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
  # The laptop is unknown at build time. The live image finds a disk with every
  # driver of the kernel; the installed system only has what is listed here, and
  # enableAllHardware omits VMD, eMMC behind ACPI, card readers and UFS. The
  # installer compares this set with the chosen disk before erasing it.
  hardware.enableAllHardware = true;
  boot.loader.systemd-boot.enable = true;
  # Straight to the splash. Hold Space at power-on for older generations.
  boot.loader.timeout = 0;
  boot.loader.efi.canTouchEfiVariables = false;
  boot.initrd.availableKernelModules = [ "vmd" "mmc_block" "sdhci_acpi" "rtsx_pci" "rtsx_pci_sdmmc"
    "rtsx_usb" "rtsx_usb_sdmmc" "ufshcd_pci" "intel_lpss_pci" "intel_lpss_acpi" "xhci_pci" "ahci" "nvme" "usbhid"
    "usb_storage" "sd_mod" "sdhci_pci" "virtio_pci" "virtio_blk" ];
  fileSystems = lib.listToAttrs (map (partition: lib.nameValuePair partition.mount {
    device = "/dev/disk/by-label/${partition.label}";
    fsType = partition.filesystem;
    options = if partition.filesystem == "vfat" then [ "umask=0077" ] else [ "defaults" "x-systemd.device-timeout=30s" ];
  }) installer.layout);
  users.users.root.initialHashedPassword = "!";
  zramSwap.enable = true;
  boot.kernelParams = [ "console=tty0" "plymouth.ignore-serial-consoles"
    "plymouth.use-simpledrm=1" "quiet" ];
  boot.consoleLogLevel = 3;
}
