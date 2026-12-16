{ pkgs, source }:
let
  upstream = source + "/personal/upstream";
  avatar = pkgs.writeShellApplication {
    name = "xos-avatar";
    runtimeInputs = [ pkgs.coreutils ];
    text = builtins.readFile ../personal/upstream/system/usr/lib/impasto/avatar;
  };
  avatarPolicy = pkgs.runCommand "xos-avatar-policy" {} ''
    mkdir -p $out/share/polkit-1/actions
    substitute ${upstream}/system/usr/share/polkit-1/actions/org.impasto.avatar.policy \
      $out/share/polkit-1/actions/org.xos.avatar.policy \
      --replace-fail /usr/lib/impasto/avatar ${avatar}/bin/xos-avatar
  '';
  splash = pkgs.runCommand "xos-plymouth-theme" { nativeBuildInputs = [ pkgs.librsvg ]; } ''
    destination=$out/share/plymouth/themes/xos
    mkdir -p "$destination"
    cp ${upstream}/system/usr/share/plymouth/themes/impasto/*.png "$destination/"
    cp ${upstream}/system/usr/share/plymouth/themes/impasto/impasto.script "$destination/xos.script"
    substitute ${upstream}/system/usr/share/plymouth/themes/impasto/impasto.plymouth "$destination/xos.plymouth" \
      --replace-fail Name=impasto Name=XOS \
      --replace-fail /usr/share/plymouth/themes/impasto "$destination" \
      --replace-fail impasto.script xos.script
    rm "$destination/wordmark.png"
    rsvg-convert -w 960 ${pkgs.writeText "xos.svg" (builtins.readFile ../assets/xos.svg)} -o "$destination/wordmark.png"
    install -Dm644 ${upstream}/LICENSE $out/share/licenses/xos-plymouth/LICENSE
  '';
in { inherit avatar avatarPolicy splash; }
