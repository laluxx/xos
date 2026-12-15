{
  description = "XOS: reproducible pixel desktop, live ISO, VM and Wayland playground";
  inputs.nixpkgs.url = "github:NixOS/nixpkgs/nixos-unstable";

  outputs = { self, nixpkgs }:
    let
      declarationLock = builtins.fromJSON (builtins.readFile ./system.lock.json);
      declarationsValid =
        builtins.hashFile "sha256" ./xos.json == declarationLock.manifest_sha256
        && builtins.hashFile "sha256" ./profiles.json == declarationLock.profiles_sha256
        && builtins.all (name:
          builtins.hashFile "sha256" (./. + "/${name}") == declarationLock.source_files.${name}
        ) [ "system.mon" "profiles.mon" "XOS/System.mon" "XOS/Profiles.mon" ];
      catalogue = assert lib.assertMsg declarationsValid
        "XOS declarations are stale; run make run ARGS=--configure";
        builtins.fromJSON (builtins.readFile ./profiles.json);
      manifest = (builtins.head (builtins.filter (profile:
        profile.id == catalogue.default) catalogue.profiles)).manifest;
      system = manifest.system;
      pkgs = import nixpkgs { inherit system; };
      nestedPkgs = import nixpkgs {
        inherit system;
        overlays = [ (final: previous: {
          aquamarine = previous.aquamarine.overrideAttrs (old: {
            patches = (old.patches or [ ]) ++ [ ./patches/aquamarine-wayland-versions.patch ];
          });
        }) ];
      };
      lib = nixpkgs.lib;
      # Runtime references use a stable projection, not the entire checkout.
      # Evaluate templates from the original flake; filtered store paths can
      # be absent during dry-run evaluation.
      source = import ./nix/source.nix { root = ./.; };
      workshopSource = import ./nix/source.nix { root = ./.; workshop = true; };
      packages = import ./nix/packages.nix { inherit pkgs source manifest; };
      nestedPackages = import ./nix/packages.nix { pkgs = nestedPkgs; inherit source manifest; };
      families = lib.listToAttrs (map (profile: {
        name = profile.id;
        value = let
          manifest = profile.manifest;
          packages = import ./nix/packages.nix { inherit pkgs source manifest; };
          nested = import ./nix/packages.nix { pkgs = nestedPkgs; inherit source manifest; };
          common = { xosPackages = packages; xosSource = source; xosPkgs = pkgs; inherit manifest; };
        in {
          inherit common;
          installLab = let
            next = nixpkgs.lib.nixosSystem {
              inherit system;
              specialArgs = common // { labGeneration = "B"; };
              modules = [ ./nix/desktop.nix ./nix/installed-lab.nix ];
            };
            target = nixpkgs.lib.nixosSystem {
              inherit system;
              specialArgs = common // { labGeneration = "A"; };
              modules = [ ./nix/desktop.nix ./nix/installed-lab.nix {
                # A references B, so the complete second closure is installed offline.
                environment.etc."xos/lab-next".text = "${next.config.system.build.toplevel}\n";
              } ];
            };
          in nixpkgs.lib.nixosSystem {
            inherit system;
            specialArgs = common // { target = target.config.system.build.toplevel; };
            modules = [ ./nix/desktop.nix ./nix/iso.nix ./nix/install-lab.nix ];
          };
          playground = nested.playground;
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
        };
      }) catalogue.profiles);
      defaultFamily = families.${catalogue.default};
      common = defaultFamily.common;
    in {
      lib.profiles = lib.mapAttrs (_: family: family.common.manifest) families;
      nixosConfigurations = { inherit (defaultFamily) vm iso; } //
        lib.listToAttrs (lib.concatMap (id: [
          (lib.nameValuePair "${id}-vm" families.${id}.vm)
          (lib.nameValuePair "${id}-iso" families.${id}.iso)
        ]) (builtins.attrNames families));
      packages.${system} = {
        workflow-lint = pkgs.actionlint;
        default = packages.cli;
        playground = nestedPackages.playground;
        vm = defaultFamily.vm.config.system.build.vm;
        iso = defaultFamily.iso.config.system.build.isoImage;
      } // lib.listToAttrs (lib.concatMap (id: [
        (lib.nameValuePair "iso-${id}" families.${id}.iso.config.system.build.isoImage)
        (lib.nameValuePair "install-lab-${id}" families.${id}.installLab.config.system.build.isoImage)
        (lib.nameValuePair "vm-${id}" families.${id}.vm.config.system.build.vm)
        (lib.nameValuePair "playground-${id}" families.${id}.playground)
      ]) (builtins.attrNames families));
      checks.${system} = {
        iso-service-policy = let
          readiness = defaultFamily.iso.config.systemd.services.xos-live-ready;
          activated = readiness.requires ++ readiness.wants;
        in assert lib.assertMsg (builtins.all (unit: builtins.elem unit activated) readiness.after)
          "XOS readiness must activate the services it checks, including D-Bus-activated services";
          pkgs.writeText "xos-iso-service-policy" "checked services are explicit boot dependencies";
        container-smoke = pkgs.writeText "xos-container-smoke" "XOS pinned builder readiness";
        unit = pkgs.runCommand "xos-regressions" {
          nativeBuildInputs = [ pkgs.python3 pkgs.gnumake pkgs.nix ];
        } ''
          cp -r ${workshopSource} source
          chmod -R u+w source
          cd source
          make test ARGS=--unit
          mkdir -p $out
          touch $out/passed
        '';
        wayland = pkgs.runCommand "xos-headless-wayland" {
          nativeBuildInputs = nestedPackages.runtime ++ [ pkgs.gnumake ];
        } ''
          export HOME=$TMPDIR/home
          mkdir -p "$HOME"
          cp -r ${workshopSource} source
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
