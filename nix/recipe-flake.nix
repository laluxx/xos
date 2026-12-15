# Standalone data-only recipe lowering; copied into a private, locked flake.
{
  description = "XOS experimental package recipe";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";
  outputs = { self, nixpkgs }:
    let
      system = "x86_64-linux";
      pkgs = import nixpkgs { inherit system; };
      recipe = builtins.fromJSON (builtins.readFile ./recipe.json);
      details = if recipe.details then "1" else "0";
      runtime = map (name: pkgs.${name}) recipe.runtime_inputs;
      native = map (name: pkgs.${name}) recipe.native_inputs;
    in {
      packages.${system}.default =
        assert recipe.builder == "shell-script";
        assert recipe.name == "xos-session-info";
        assert recipe.phases == [ "install" "installCheck" ];
        assert recipe.native_inputs == [ "makeWrapper" ];
        assert recipe.runtime_inputs == [ "coreutils" ];
        assert builtins.hashFile "sha256" ./source.sh == recipe.sha256;
        pkgs.stdenvNoCC.mkDerivation {
          pname = "${recipe.name}-${recipe.variant}";
          inherit (recipe) version;
          src = ./source.sh;
          dontUnpack = true;
          dontConfigure = true;
          dontBuild = true;
          nativeBuildInputs = native;
          installPhase = ''
            runHook preInstall
            mkdir -p "$out/bin"
            { printf '#!%s\n' '${pkgs.runtimeShell}'; cat "$src"; } > "$out/bin/xos-session-info"
            substituteInPlace "$out/bin/xos-session-info" --replace-fail '@details@' '${details}'
            chmod +x "$out/bin/xos-session-info"
            wrapProgram "$out/bin/xos-session-info" --set PATH '${pkgs.lib.makeBinPath runtime}'
            runHook postInstall
          '';
          doInstallCheck = true;
          installCheckPhase = ''
            runHook preInstallCheck
            test "$("$out/bin/xos-session-info" --self-test)" = '${details}'
            XDG_CURRENT_DESKTOP=XOS XDG_SESSION_TYPE=wayland "$out/bin/xos-session-info" > session.txt
            grep -Fx 'Desktop: XOS' session.txt
            ${if recipe.details then "grep -q '^Kernel: ' session.txt" else "if grep -q '^Kernel: ' session.txt; then exit 1; fi"}
            runHook postInstallCheck
          '';
        };
    };
}
