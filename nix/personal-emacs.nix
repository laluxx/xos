{ pkgs }:
let
  lib = pkgs.lib;
  pin = (builtins.fromJSON (builtins.readFile ../personal-builds.json)).emacs;
  # Retain all security backports from this exact Nixpkgs revision. The source
  # revision matches the running editor; Nix's relocation/JIT patches remain in
  # make-emacs.nix. Never silently drop a security patch to make a build pass.
  names = [ "CVE-2026-108976.patch" "CVE-2024-53920.patch"
    "fix-arbitrary-code-execution-in-dot-dir-locals-dot-el-handling.patch"
    "fix-regression-after--fix-arbitrary-code-execution-in-dot-dir-locals-dot-el-handling.patch" ];
  security = builtins.filter (path: builtins.any
    (name: lib.hasSuffix "-${name}" (toString path)) names) pkgs.emacs-pgtk.patches;
  base = assert builtins.length security == builtins.length names;
    pkgs.callPackage (import (pkgs.path + "/pkgs/applications/editors/emacs/make-emacs.nix") {
      pname = "emacs";
      inherit (pin) version;
      variant = "mainline";
      src = pkgs.fetchurl { inherit (pin) url sha256; name = "emacs-${pin.revision}.tar.gz"; };
      patches = _: security;
      meta = pkgs.emacs-pgtk.meta;
    }) {
      inherit (pkgs.darwin) sigtool;
      withPgtk = true;
      withAcl = true;
      withAlsaLib = true;
      withCairo = true;
      withXwidgets = false;
    };
  editor = base.overrideAttrs (old: {
    buildInputs = old.buildInputs ++ [ pkgs.gmp pkgs.libotf pkgs.lcms2 ];
  });
  check = pkgs.runCommand "xos-personal-emacs-features" { nativeBuildInputs = [ editor ]; } ''
    export HOME="$TMPDIR/home"
    mkdir -p "$HOME"
    emacs --batch -Q --eval '(progn
      (unless (equal emacs-version "${pin.version}") (error "Wrong editor version"))
      (dolist (feature (quote ("ACL" "CAIRO" "GMP" "LCMS2" "LIBOTF" "SOUND" "PGTK" "NATIVE_COMP" "TREE_SITTER" "THREADS" "DBUS" "SQLITE3" "MODULES" "PNG" "JPEG" "RSVG")))
        (unless (member feature (split-string system-configuration-features))
          (error "Required editor feature missing: %s (%s)" feature system-configuration-features)))
      (unless (and (native-comp-available-p) (treesit-available-p) (sqlite-available-p) (json-available-p))
        (error "Required editor runtime feature unavailable"))
      (princ system-configuration-features))' > "$out"
  '';
in { inherit editor check; }
