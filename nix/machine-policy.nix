# Validate backend input and project it without resolving profile inheritance.
let
  validate = machine:
    if !builtins.isAttrs machine || builtins.attrNames machine != [ "hostname" "locale" "timezone" ]
    then throw "Invalid machine policy: expected exactly hostname, timezone and locale"
    else if !(builtins.all (name: builtins.isString machine.${name}) [ "hostname" "timezone" "locale" ])
    then throw "Invalid machine policy: fields must be strings"
    else if builtins.match "[a-z0-9]([a-z0-9-]{0,61}[a-z0-9])?" machine.hostname == null
    then throw "Invalid machine.hostname"
    else if builtins.stringLength machine.timezone > 255
      || builtins.match "[A-Za-z0-9_+-]+(/[A-Za-z0-9_+-]+)*" machine.timezone == null
    then throw "Invalid machine.timezone"
    else if builtins.match "[a-z]{2,3}_[A-Z]{2}\\.UTF-8" machine.locale == null
    then throw "Invalid machine.locale"
    else machine;
  project = value: let machine = validate value; in {
    networking.hostName = machine.hostname;
    time.timeZone = machine.timezone;
    i18n.defaultLocale = machine.locale;
  };
in { inherit validate project; }
