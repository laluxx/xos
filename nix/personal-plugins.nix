{ pkgs }:
let
  lock = builtins.fromJSON (builtins.readFile ../personal-builds.json);
  fetch = entry: pkgs.fetchurl { inherit (entry) url sha256; name = "${entry.revision}.tar.gz"; };
  cursor = pkgs.hyprlandPlugins.hypr-dynamic-cursors.overrideAttrs (_: {
    src = fetch lock.dynamic_cursors;
    version = "0-${builtins.substring 0 7 lock.dynamic_cursors.revision}";
    postInstall = ''
      install -Dm644 LICENSE.md $out/share/licenses/hypr-dynamic-cursors/LICENSE
    '';
  });
  glass = pkgs.hyprlandPlugins.mkHyprlandPlugin {
    pluginName = "hyprglass";
    version = lock.hyprglass.version;
    src = fetch lock.hyprglass;
    nativeBuildInputs = [ pkgs.wayland-scanner ];
    makeFlags = [ "HYPRGLASS_VERSION=${lock.hyprglass.version}" ];
    installPhase = ''
      runHook preInstall
      mkdir -p $out/lib
      cp hyprglass.so $out/lib/libhyprglass.so
      install -Dm644 LICENSE $out/share/licenses/hyprglass/LICENSE
      runHook postInstall
    '';
    meta = { description = "Current captured HyprGlass plugin"; license = pkgs.lib.licenses.bsd3; };
  };
in assert pkgs.hyprland.version == lock.hyprland_version; { inherit cursor glass; }
