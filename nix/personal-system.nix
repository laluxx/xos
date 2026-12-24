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
  splash = (import ./boot-theme { inherit pkgs source; }).splash;
in { inherit avatar avatarPolicy splash; }
