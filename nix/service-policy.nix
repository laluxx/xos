# Backend capabilities, not profile composition. Keep unsupported policy visible.
let
  supported = [ "network" "audio" "personal" "printing" "bluetooth"
    "desktop-integration" "containers" "virtualization" "remote-access" ];
  unique = seen: values:
    values == [] || (!(builtins.elem (builtins.head values) seen)
      && unique (seen ++ [ (builtins.head values) ]) (builtins.tail values));
  validate = profile: services:
    if !builtins.isList services
      || !(builtins.all builtins.isString services)
    then throw "Invalid services for profile ${profile}: expected a list of service names"
    else if !(unique [] services)
    then throw "Duplicate services for profile ${profile}"
    else let unknown = builtins.filter (service: !(builtins.elem service supported)) services;
    in if unknown != []
      then throw "Unsupported services for profile ${profile}: ${builtins.toJSON unknown}"
      else services;
in { inherit supported validate; }
