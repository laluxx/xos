{ pkgs, source }:
let
  pin = (builtins.fromJSON (builtins.readFile ../personal-builds.json)).pokeget;
  archive = pkgs.fetchurl { inherit (pin) url sha256; };
  sprites = pkgs.fetchurl { inherit (pin.sprites) url sha256; };
  src = pkgs.runCommand "xos-pokeget-source-${pin.revision}" { } ''
    mkdir -p $out/data/pokesprite
    tar -xzf ${archive} --strip-components=1 -C $out
    tar -xzf ${sprites} --strip-components=1 -C $out/data/pokesprite
    cmp $out/Cargo.lock ${./pokeget-Cargo.lock}
  '';
  compiled = pkgs.rustPlatform.buildRustPackage {
    pname = "xos-pokeget";
    inherit (pin) version;
    inherit src;
    # Each registry dependency is fixed by the captured upstream Cargo.lock.
    # No generated vendor cache or host binary is imported.
    cargoLock.lockFile = ./pokeget-Cargo.lock;
    meta = {
      description = "The captured pokeget fork with ban lists and saved terminal names";
      homepage = "https://github.com/laluxx/pokeget-rs";
      license = pkgs.lib.licenses.mit;
      mainProgram = "pokeget";
    };
  };
  package = pkgs.symlinkJoin {
    name = "xos-pokeget-${pin.version}-with-notices";
    paths = [ compiled ];
    meta = compiled.meta;
    postBuild = ''
      mkdir -p $out/share/doc/xos-pokeget
      cp ${src}/LICENSE $out/share/doc/xos-pokeget/LICENSE
      cp ${src}/data/pokesprite/license.md $out/share/doc/xos-pokeget/pokesprite-license.md
      cp ${src}/data/pokesprite/contributors.md $out/share/doc/xos-pokeget/pokesprite-contributors.md
    '';
  };
  check = pkgs.runCommand "xos-pokeget-offline-behavior" {
    nativeBuildInputs = [ package pkgs.python3 pkgs.bash pkgs.coreutils pkgs.gnugrep ];
  } ''
    export HOME=$TMPDIR/home
    mkdir -p "$HOME/.config/pokeget"
    export POKEGET_SHINY_RATE=256
    python3 - <<'PY'
import csv, os, subprocess
from pathlib import Path
home=Path(os.environ['HOME'])
config=home/'.config/pokeget'
# One allowed name makes random selection deterministic, proving exclusion
# rather than hoping a prohibited name does not appear in a few samples.
with open('${src}/data/names.csv') as stream:
    names=[row[1] for row in csv.reader(stream)]
assert 'pikachu' in names
(config/'banlist').write_text('\n'.join(name for name in names if name!='pikachu')+'\n')
for region in ('random','kanto'):
    for _ in range(3):
        result=subprocess.run(['pokeget',region,'--save-last-name','--hide-name'],capture_output=True,timeout=20,check=True)
        assert result.stdout, 'Embedded sprite missing'
        assert (config/'last-name').read_text()=='Pikachu'
# Test the owner's exact helper separately; leave at least one random name
# allowed above, because the upstream fork does not reject an all-banned set.
(config/'banlist').write_text('Chewtle\n')
(config/'last-name').write_text('Pikachu')
helper='${source}/personal/home/.local/bin/pokeget-ban-last'
for _ in range(2):
    subprocess.run(['bash',helper],capture_output=True,check=True,timeout=5)
assert (config/'banlist').read_text().splitlines()==['Chewtle','Pikachu']
# The production Bash startup must retain the measured shiny rate and shortcut.
bashrc=Path('${source}/personal/home/.bashrc').read_text()
assert 'export POKEGET_SHINY_RATE=256' in bashrc
assert 'pokeget-ban-last' in bashrc and 'pokeget random --save-last-name --hide-name' in bashrc
PY
    mkdir -p $out
    printf '%s\n' 'Pinned embedded sprites, ban exclusion, saved name and idempotent ban helper passed offline.' > $out/passed
  '';
in { inherit package check; }
