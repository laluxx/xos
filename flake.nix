{
  description = "XOS: reproducible pixel desktop, live ISO, VM and Wayland playground";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      manifest = builtins.fromJSON (builtins.readFile ./xos.json);
      system = manifest.system;
      pkgs = import nixpkgs {
        inherit system;
        overlays = [ (final: previous: {
          aquamarine = previous.aquamarine.overrideAttrs (old: {
            patches = (old.patches or [ ]) ++ [ ./patches/aquamarine-wayland-versions.patch ];
          });
        }) ];
      };
      lib = pkgs.lib;
      source = lib.cleanSourceWith {
        src = ./.;
        filter = path: type:
          let name = baseNameOf path; in
          !(builtins.elem name [ ".git" ".state" "__pycache__" "artifacts" ])
          && !(lib.hasPrefix "result" name)
          && !(lib.hasSuffix ".qcow2" name || lib.hasSuffix ".iso" name);
      };
      packages = import ./nix/packages.nix { inherit pkgs source manifest; };
      common = { xosPackages = packages; xosSource = source; xosPkgs = pkgs; inherit manifest; };
      vm = nixpkgs.lib.nixosSystem {
        inherit system;
        specialArgs = common;
        modules = [ ./nix/desktop.nix ./nix/vm.nix ];
      };
      iso = nixpkgs.lib.nixosSystem {
        inherit system;
        specialArgs = common;
        modules = [ ./nix/desktop.nix ./nix/iso.nix ];
      };
    in {
      nixosConfigurations = { inherit vm iso; };
      packages.${system} = {
        default = packages.cli;
        playground = packages.playground;
        vm = vm.config.system.build.vm;
        iso = iso.config.system.build.isoImage;
      };
      checks.${system} = {
        unit = pkgs.runCommand "xos-regressions" {
          nativeBuildInputs = [ pkgs.python3 pkgs.gnumake pkgs.nix ];
        } ''
          cp -r ${source} source
          chmod -R u+w source
          cd source
          make test ARGS=--unit
          mkdir -p $out
          touch $out/passed
        '';
        wayland = pkgs.runCommand "xos-headless-wayland" {
          nativeBuildInputs = packages.runtime ++ [ pkgs.gnumake ];
        } ''
          export HOME=$TMPDIR/home
          mkdir -p "$HOME"
          cp -r ${source} source
          cd source
          make test ARGS=--wayland
          mkdir -p $out
          cp -r "$HOME/.local/state/xos" $out/artifacts
        '';
        desktop-boot = import ./nix/boot-test.nix { inherit pkgs common; };
      };
      devShells.${system}.default = pkgs.mkShell {
        packages = packages.runtime ++ [ pkgs.gnumake pkgs.nix pkgs.qemu ];
      };
    };
}
