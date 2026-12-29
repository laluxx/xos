# Enumerate names without forcing any derivation or complete NixOS graph.
{ flake, system }:
let
  derivations = category: map (name: "${category}.${system}.${name}.drvPath")
    (builtins.attrNames flake.${category}.${system});
in derivations "packages" ++ derivations "checks" ++ derivations "devShells"
  ++ map (name: "nixosConfigurations.${name}.config.system.build.toplevel.drvPath")
    (builtins.attrNames flake.nixosConfigurations)
