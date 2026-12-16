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
  personal = builtins.elem "personal" manifest.services;
  editor = if personal then (import ./personal-emacs.nix { inherit pkgs; }).editor else pkgs.emacs-pgtk;
  pokeget = (import ./personal-pokeget.nix { inherit pkgs source; }).package;
  remotePin = (builtins.fromJSON (builtins.readFile ../personal-builds.json)).anydesk;
  remote = pkgs.anydesk.overrideAttrs (_: {
    inherit (remotePin) version;
    src = pkgs.fetchurl { inherit (remotePin) url sha256;
      curlOptsList = [ "--user-agent" "Mozilla/5.0" ]; };
  });
  plugins = import ./personal-plugins.nix { inherit pkgs; };
  shell = if personal then pkgs.symlinkJoin {
    name = "xos-quickshell-current";
    paths = [ pkgs.quickshell ];
    nativeBuildInputs = [ pkgs.makeWrapper ];
    postBuild = ''
      wrapProgram $out/bin/quickshell --prefix QML_IMPORT_PATH : ${pkgs.qt6.qtmultimedia}/${pkgs.qt6.qtbase.qtQmlPrefix}
    '';
  } else pkgs.quickshell;
  pdfHelper = pkgs.runCommand "xos-epdfinfo" {} ''
    mkdir -p $out/bin
    find ${pkgs.emacsPackages.pdf-tools} -type f -name epdfinfo -executable > helpers
    test "$(wc -l < helpers)" -eq 1
    ln -s "$(cat helpers)" $out/bin/epdfinfo
  '';
  grammars = pkgs.runCommand "xos-current-editor-grammars" {} ''
    mkdir -p $out
    ln -s ${pkgs.tree-sitter-grammars.tree-sitter-llvm}/parser $out/libtree-sitter-llvm.so
    ln -s ${pkgs.tree-sitter-grammars.tree-sitter-typescript}/parser $out/libtree-sitter-typescript.so
  '';
  runtime = map (package: if package.nix == "quickshell" then shell else
    if personal && package.nix == "emacs-pgtk" then editor else
    if package.nix == "xos.anydesk" then remote else
    if package.nix == "xos.pokeget" then pokeget else
    if package.nix == "xos.hyprglass" then plugins.glass else
    if personal && package.nix == "hyprlandPlugins.hypr-dynamic-cursors" then plugins.cursor else
    lib.getAttrFromPath (lib.splitString "." package.nix) pkgs) manifest.packages
    ++ lib.optional personal pdfHelper;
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
  laptopClient = pkgs.writeShellApplication {
    name = "xos-laptop-client";
    runtimeInputs = [ pkgs.python3 ];
    text = ''
      export PYTHONPATH=${source}
      export PYTHONDONTWRITEBYTECODE=1
      exec python3 -B -m xos.laptop client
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
        export XOS_HYPR_PLUGINS="${plugins.cursor}/lib/libhypr-dynamic-cursors.so:${plugins.glass}/lib/libhyprglass.so"
        export XOS_EMACS_GRAMMARS=${grammars}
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
in { inherit assets cli configName runtime session playground personalSession shell editor remote laptopClient; }
