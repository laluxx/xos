# The part of the desktop that no public cache has, as a small binary cache.
# cache.lock.json lists what cache.nixos.org serves; anything unlisted is
# carried, so a stale lock makes the stick larger, never broken.
{ pkgs, lib, desktop, seed }:
pkgs.stdenv.mkDerivation {
  name = "xos-desktop-payload";
  __structuredAttrs = true;
  preferLocalBuild = true;
  exportReferencesGraph = { closure = [ desktop ]; base = [ seed ]; };
  nativeBuildInputs = [ pkgs.python3 pkgs.nix pkgs.zstd ];
  buildCommand = ''
    mkdir -p $out/nar
    python3 - ${../cache.lock.json} <<'PY'
    import json, os, sys
    data = json.load(open(os.environ["NIX_ATTRS_JSON_FILE"]))
    skip = set(json.load(open(sys.argv[1]))["paths"])
    skip |= {row["path"].split("/")[-1] for row in data["base"]}
    rows = [row for row in data["closure"] if row["path"].split("/")[-1] not in skip]
    json.dump({"closure": rows}, open("carried.json", "w"))
    print("carried paths:", len(rows), "bytes:", sum(row["narSize"] for row in rows))
    PY
    NIX_ATTRS_JSON_FILE=$PWD/carried.json python3 -P \
      ${pkgs.path}/pkgs/build-support/binary-cache/make-binary-cache.py --compression zstd
    mkdir $out/build-trace-v2 $out/realisations $out/debuginfo $out/log
  '';
}
