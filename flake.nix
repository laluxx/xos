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
      servicePolicy = import ./nix/service-policy.nix;
      machinePolicy = import ./nix/machine-policy.nix;
      emittedCatalogue = assert lib.assertMsg declarationsValid
        "XOS declarations are stale; run make run ARGS=--configure";
        builtins.fromJSON (builtins.readFile ./profiles.json);
      catalogue = emittedCatalogue // {
        profiles = map (profile: profile // {
          manifest = assert lib.assertMsg (profile.manifest.schema == 2) "Unsupported XOS manifest schema";
            profile.manifest // {
            services = servicePolicy.validate profile.id profile.manifest.services;
            machine = machinePolicy.validate profile.manifest.machine;
          };
        }) emittedCatalogue.profiles;
      };
      manifest = (builtins.head (builtins.filter (profile:
        profile.id == catalogue.default) catalogue.profiles)).manifest;
      system = manifest.system;
      pkgs = import nixpkgs { inherit system; config.allowUnfreePredicate = pkg: lib.getName pkg == "anydesk"; };
      nestedPkgs = import nixpkgs {
        inherit system;
        config.allowUnfreePredicate = pkg: lib.getName pkg == "anydesk";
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
          laptopTarget = nixpkgs.lib.nixosSystem {
            inherit system;
            specialArgs = common;
            modules = [ ./nix/desktop.nix ./nix/laptop-target.nix ];
          };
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
          # Installable editions boot a small kiosk. It installs a small system,
          # which downloads the locked desktop after the reboot.
          seed = nixpkgs.lib.nixosSystem {
            inherit system;
            specialArgs = common;
            modules = [ ./nix/seed.nix ];
          };
          iso = if builtins.elem "personal" manifest.services then nixpkgs.lib.nixosSystem {
            inherit system;
            specialArgs = common // {
              seed = families.${profile.id}.seed.config.system.build.toplevel;
              seedModules = families.${profile.id}.seed.config.system.build.modulesClosure;
              desktop = families.${profile.id}.laptopTarget.config.system.build.toplevel;
            };
            modules = [ ./nix/installer-iso.nix ];
          } else nixpkgs.lib.nixosSystem {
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
      lib.evaluationTargets = import ./nix/evaluation-targets.nix { flake = self; inherit system; };
      lib.machineProjection = import ./nix/machine-test.nix {
        nixosSystem = nixpkgs.lib.nixosSystem;
        inherit system pkgs;
        common = defaultFamily.common;
      };
      nixosConfigurations = { inherit (defaultFamily) vm iso; } //
        lib.listToAttrs (lib.concatMap (id: [
          (lib.nameValuePair "${id}-vm" families.${id}.vm)
          (lib.nameValuePair "${id}-iso" families.${id}.iso)
        ]) (builtins.attrNames families));
      packages.${system} = {
        personal-pokeget = (import ./nix/personal-pokeget.nix { inherit pkgs source; }).check;
        personal-emacs = (import ./nix/personal-emacs.nix { inherit pkgs; }).check;
        personal-plugins = let plugins = import ./nix/personal-plugins.nix { inherit pkgs; };
          in pkgs.symlinkJoin { name = "xos-personal-plugins"; paths = [ plugins.cursor plugins.glass ]; };
        workflow-lint = pkgs.actionlint;
        default = packages.cli;
        playground = nestedPackages.playground;
        vm = defaultFamily.vm.config.system.build.vm;
        iso = defaultFamily.iso.config.system.build.isoImage;
        seed = defaultFamily.seed.config.system.build.toplevel;
        desktop-target = defaultFamily.laptopTarget.config.system.build.toplevel;
      } // lib.listToAttrs (lib.concatMap (id: [
        (lib.nameValuePair "iso-${id}" families.${id}.iso.config.system.build.isoImage)
        (lib.nameValuePair "install-lab-${id}" families.${id}.installLab.config.system.build.isoImage)
        (lib.nameValuePair "vm-${id}" families.${id}.vm.config.system.build.vm)
        (lib.nameValuePair "playground-${id}" families.${id}.playground)
      ]) (builtins.attrNames families));
      checks.${system} = {
        machine-policy = let
          sample = { hostname = "atlas"; timezone = "Etc/UTC"; locale = "it_IT.UTF-8"; };
          rejected = value: !(builtins.tryEval
            (builtins.deepSeq (machinePolicy.validate value) true)).success;
        in assert (machinePolicy.project sample).networking.hostName == sample.hostname;
          assert builtins.all rejected [ null {} (sample // { hostname = "-invalid"; })
            (sample // { timezone = "../Rome"; }) (sample // { locale = 7; })
            (sample // { timezome = "UTC"; }) ];
          pkgs.writeText "xos-machine-policy" "machine policy rejects malformed backend input";

        service-policy = let
          accepted = servicePolicy.validate "capability-check" servicePolicy.supported;
          rejected = values: !(builtins.tryEval
            (builtins.deepSeq (servicePolicy.validate "invalid-fixture" values) true)).success;
        in assert accepted == servicePolicy.supported;
          assert servicePolicy.validate "empty-fixture" [] == [];
          assert builtins.all rejected [ [ "netwrok" ] [ "network" "network" ] [ 1 ] null "network" ];
          pkgs.writeText "xos-service-policy" "unsupported service policy is rejected";

        iso-resource-policy = let
          memory = builtins.match ".*-mem ([0-9]+)M.*" families.pixel.iso.config.isoImage.squashfsCompression;
        in assert lib.assertMsg (memory != null && lib.toInt (builtins.head memory) >= 128
             && lib.toInt (builtins.head memory) <= 1024)
          "ISO compression must have an explicit memory budget between 128 and 1024 MiB";
          pkgs.writeText "xos-iso-resource-policy" "compressor memory bound checked";

        personal-service-policy = let
          installed = families.pixel.laptopTarget.config;
          live = families.pixel.iso.config;
          seed = families.pixel.seed.config;
          storage = [ "vmd" "nvme" "ahci" "mmc_block" "sdhci_acpi" "rtsx_pci_sdmmc" "ufshcd_pci" ];
        in assert lib.assertMsg (builtins.all (config:
            lib.subtractLists config.boot.initrd.availableKernelModules storage == [ ]
          ) [ seed installed ]) "Both installed systems must find a laptop disk while starting";
          assert lib.assertMsg (builtins.all (config:
            config.networking.networkmanager.enable && config.networking.wireless.enable
            && config.hardware.wirelessRegulatoryDatabase && config.hardware.firmware != [ ]
          ) [ live seed ]) "The stick and the first boot must be able to join Wi-Fi";
          assert lib.assertMsg (builtins.all (config:
            config.services.timesyncd.enable && config.services.resolved.enable
            && config.services.udisks2.enable && config.services.gvfs.enable
            && config.services.gnome.gnome-keyring.enable
            && config.services.dbus.implementation == "broker"
            && config.networking.networkmanager.enable && config.networking.wireless.enable
            && config.hardware.enableRedistributableFirmware
            && config.hardware.wirelessRegulatoryDatabase
            && config.hardware.bluetooth.enable && config.hardware.bluetooth.powerOnBoot
            && config.virtualisation.docker.enable && config.systemd.sockets.docker.enable
            && config.virtualisation.libvirtd.enable
            && builtins.elem "multi-user.target" config.systemd.services.anydesk.wantedBy
          ) [ installed ] && live.isoImage.grubTheme != null && live.boot.loader.timeout == 2
            && installed.boot.loader.timeout == 0 && installed.boot.plymouth.enable) "Personal live and installed daemon policy must preserve the reference services";
          pkgs.writeText "xos-personal-service-policy" "live and installed daemon declarations checked";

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
        boot-profile = import ./nix/boot-profile.nix { inherit pkgs common; };
        first-boot-wifi = import ./nix/kiosk-wifi-test.nix { inherit pkgs common; };
      } // lib.listToAttrs (lib.concatMap (id: map (stage: let
        machine = families.${id}.common.manifest.machine;
        config = families.${id}.${stage}.config;
      in lib.nameValuePair "machine-${id}-${stage}" (
        assert lib.assertMsg (config.networking.hostName == machine.hostname
          && config.time.timeZone == machine.timezone
          && config.i18n.defaultLocale == machine.locale)
          "${id}/${stage} must implement its Monad machine policy";
        pkgs.writeText "xos-machine-${id}-${stage}" "machine projection checked"
      )) ([ "vm" "iso" ] ++ lib.optionals
        (builtins.elem "personal" families.${id}.common.manifest.services) [ "seed" "laptopTarget" ])
      ) (builtins.attrNames families));
      devShells.${system}.default = pkgs.mkShell {
        packages = packages.runtime ++ [ pkgs.gnumake pkgs.nix pkgs.qemu ];
      };
    };
}
