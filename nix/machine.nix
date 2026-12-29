{ manifest, ... }:
(import ./machine-policy.nix).project manifest.machine
