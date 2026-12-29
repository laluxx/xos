# Isolated configuration evaluation, never a buildable installation fixture.
{ nixosSystem, system, pkgs, common }:
let
  expected = { hostname = "atlas"; timezone = "Etc/UTC"; locale = "it_IT.UTF-8"; };
  args = common // { manifest = common.manifest // { machine = expected; }; };
  desktop = nixosSystem {
    inherit system;
    specialArgs = args;
    modules = [ ./desktop.nix ];
  };
  installer = nixosSystem {
    inherit system;
    specialArgs = args // {
      # Only policy fields are observed. These placeholders must never become
      # installation media or claim a realized seed/desktop closure.
      seed = pkgs.emptyDirectory;
      seedModules = pkgs.emptyDirectory;
      desktop = pkgs.emptyDirectory;
    };
    modules = [ ./installer-iso.nix ];
  };
  project = config: {
    hostname = config.networking.hostName;
    timezone = config.time.timeZone;
    locale = config.i18n.defaultLocale;
  };
  observed = { desktop = project desktop.config; installer = project installer.config; };
in assert builtins.all (value: value == expected) (builtins.attrValues observed);
{ kind = "configuration-projection-test"; inherit expected observed; }
