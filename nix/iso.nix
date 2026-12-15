{ lib, pkgs, modulesPath, manifest, xosSource, ... }:
let
  splash = pkgs.runCommand "xos-boot-artwork" {
    nativeBuildInputs = [ pkgs.librsvg pkgs.imagemagick ];
  } ''
    mkdir -p $out
    rsvg-convert -w 960 -h 320 ${xosSource}/assets/xos.svg -o banner.png
    magick -size 1024x768 xc:'#0b1018' banner.png -gravity north -geometry +0+24 -composite PNG24:$out/efi.png
    magick $out/efi.png -resize 640x480! PNG24:$out/bios.png
  '';
in {
  imports = [ (modulesPath + "/installer/cd-dvd/installation-cd-minimal.nix") ];
  image.baseName = lib.mkForce "xos-${manifest.version}-${manifest.system}";
  isoImage = {
    volumeID = "XOS_010";
    appendToMenuLabel = " XOS pixel desktop";
    makeEfiBootable = true;
    makeUsbBootable = true;
    squashfsCompression = "zstd -Xcompression-level 6";
    splashImage = "${splash}/bios.png";
    efiSplashImage = "${splash}/efi.png";
    grubTheme = null;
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
