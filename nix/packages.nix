{ pkgs, source, manifest }:
let
  lib = pkgs.lib;
  theme = manifest.theme // lib.mapAttrs' (name: value:
    lib.nameValuePair "${name}_hex" (lib.removePrefix "#" value)) manifest.theme;
  render = file: builtins.replaceStrings
    (map (name: "@${name}@") (builtins.attrNames theme))
    (builtins.attrValues theme)
    (builtins.readFile (../desktop + "/${file}"));
  lua = lib.versionAtLeast pkgs.hyprland.version "0.55";
  configName = if lua then "hyprland.lua" else "hyprland.conf";
  assets = pkgs.runCommand "xos-desktop-${manifest.version}" { } ''
    mkdir -p $out/emacs
    cp ${pkgs.writeText "shell.qml" (render "shell.qml.in")} $out/shell.qml
    cp ${pkgs.writeText "InstallIsland.qml" (render "InstallIsland.qml.in")} $out/InstallIsland.qml
    cp ${pkgs.writeText "kitty.conf" (render "kitty.conf.in")} $out/kitty.conf
    cp ${pkgs.writeText "hyprland.lua" (render "hyprland.lua.in")} $out/hyprland.lua
    cp ${pkgs.writeText "hyprland.conf" (render "hyprland.conf.in")} $out/hyprland.conf
    cp ${pkgs.writeText "init.el" (render "init.el.in")} $out/emacs/init.el
    cp ${pkgs.writeText "early-init.el" (builtins.readFile ../desktop/early-init.el)} $out/emacs/early-init.el
    cp ${pkgs.writeText "xos-journal.el" (builtins.readFile ../desktop/xos-journal.el)} $out/emacs/xos-journal.el
  '';
  runtime = map (package: lib.getAttrFromPath (lib.splitString "." package.nix) pkgs) manifest.packages;
  personal = builtins.elem "personal" manifest.services;
  personalSession = pkgs.runCommand "xos-personal-session" {
    passthru.providedSessions = [ "xos" ];
  } ''
    mkdir -p $out/share/wayland-sessions
    cat > $out/share/wayland-sessions/xos.desktop <<EOF
    [Desktop Entry]
    Name=XOS
    Comment=Your captured Hyprland and island desktop
    Exec=${session}/bin/xos-session
    Type=Application
    DesktopNames=Hyprland
    EOF
  '';
  cli = pkgs.writeShellApplication {
    name = "xos";
    runtimeInputs = [ pkgs.python3 pkgs.gnumake pkgs.nix pkgs.util-linux ];
    text = ''
      export PYTHONPATH=${source}
      export PYTHONDONTWRITEBYTECODE=1
      if [ "$#" -eq 0 ]; then set -- run; fi
      exec python3 -B -m xos "$@"
    '';
  };
  launchTerminal = pkgs.writeShellScript "xos-open-terminal" ''
    if [ "''${XOS_SILENT_INSTALL:-0}" != 1 ]; then
      exec ${pkgs.kitty}/bin/kitty --config ${assets}/kitty.conf --directory ${source} -e ${pkgs.gnumake}/bin/make run
    fi
  '';
  sessionConfig = pkgs.writeText configName ((render "${configName}.in") +
    (if lua then ''
      hl.on("hyprland.start", function()
        hl.exec_cmd("${pkgs.quickshell}/bin/quickshell -p ${assets}/shell.qml")
        hl.exec_cmd("${launchTerminal}")
      end)
    '' else ''
      exec-once = ${pkgs.quickshell}/bin/quickshell -p ${assets}/shell.qml
      exec-once = ${launchTerminal}
    ''));
  session = pkgs.writeShellApplication {
    name = "xos-session";
    runtimeInputs = runtime;
    text = ''
      export XDG_CURRENT_DESKTOP=Hyprland
      export XDG_SESSION_TYPE=wayland
      export PYTHONPATH=${source}
      export PYTHONDONTWRITEBYTECODE=1
      ${if personal then ''
        python3 -B -m xos.personal
        export XDG_DATA_DIRS="$HOME/.local/share:/run/current-system/sw/share:''${XDG_DATA_DIRS:-}"
        exec start-hyprland --no-nixgl -- --config "$HOME/.config/hypr/hyprland.lua"
      '' else ''
        exec start-hyprland --no-nixgl -- --config ${sessionConfig}
      ''}
    '';
  };
  playground = pkgs.writeShellApplication {
    name = "xos-playground";
    runtimeInputs = runtime;
    text = ''
      export PYTHONPATH=${source}
      export PYTHONDONTWRITEBYTECODE=1
      exec python3 -B -m xos run --playground --local
    '';
  };
in { inherit assets cli configName runtime session playground personalSession; }
