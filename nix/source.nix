# Stable, content-addressed projection. Never read files via the resulting
# store path during evaluation (dry-run/read-only evaluators may not copy it).
{ root, workshop ? false }:
let
  policy = builtins.fromJSON (builtins.readFile (root + "/source-policy.json"));
  roots = policy.runtime_roots ++ (if workshop then policy.workshop_extra_roots else []);
  prefix = toString root + "/";
  split = path: builtins.filter builtins.isString
    (builtins.split "/" (builtins.substring (builtins.stringLength prefix) (builtins.stringLength path) path));
  endsWith = suffix: name:
    let n = builtins.stringLength name; m = builtins.stringLength suffix;
    in n >= m && builtins.substring (n - m) m name == suffix;
  include = path: type:
    if path == toString root then true else
    let parts = split path; top = builtins.head parts;
        pythonCache = builtins.elem top policy.python_roots && (
          builtins.any (part: builtins.elem part policy.python_cache_dirs) parts ||
          builtins.any (suffix: endsWith suffix (builtins.elemAt parts (builtins.length parts - 1))) policy.python_cache_suffixes
        );
    in builtins.elem top roots && !pythonCache;
in assert policy.schema == 1;
builtins.path {
  path = root;
  name = if workshop then "xos-workshop-source" else "xos-runtime-source";
  filter = include;
}
