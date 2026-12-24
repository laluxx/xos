{ pkgs, source }:
# Rendered at build time from the captured wallpaper and the XOS lettering.
let
  wallpaper = source + "/${(builtins.fromJSON (builtins.readFile ../../personal.json)).wallpaper.path}";
  wordmark = pkgs.writeText "wordmark.svg" ''
    <svg xmlns="http://www.w3.org/2000/svg" width="340" height="100" viewBox="0 0 17 5" fill="#cdd6f4">
      <path d="M0 0h1v1H0zM4 0h1v1H4zM1 1h1v1H1zM3 1h1v1H3zM2 2h1v1H2zM1 3h1v1H1zM3 3h1v1H3zM0 4h1v1H0zM4 4h1v1H4z"/>
      <path d="M7 0h3v1H7zM6 1h1v3H6zM10 1h1v3h-1zM7 4h3v1H7z"/>
      <path d="M13 0h4v1h-4zM12 1h1v1h-1zM13 2h3v1h-3zM16 3h1v1h-1zM12 4h4v1h-4z"/>
    </svg>
  '';
  pill = pkgs.writeText "pill.svg" ''
    <svg xmlns="http://www.w3.org/2000/svg" width="40" height="40"><rect width="40" height="40" rx="12" fill="#cba6f7"/></svg>
  '';
  background = pkgs.runCommand "xos-boot-background" { nativeBuildInputs = [ pkgs.imagemagick ]; } ''
    mkdir -p $out
    magick ${wallpaper} -resize 1920x1080^ -gravity center -extent 1920x1080 \
      -fill '#11111b' -colorize 62% -depth 8 -strip PNG24:$out/background.png
  '';
in {
inherit background;
grub = pkgs.runCommand "xos-boot-theme" {
  nativeBuildInputs = [ pkgs.imagemagick pkgs.librsvg pkgs.grub2_efi ];
} ''
  mkdir -p $out
  cp ${./theme.txt} $out/theme.txt
  cp ${background}/background.png $out/
  rsvg-convert ${wordmark} -o $out/wordmark.png
  rsvg-convert ${pill} -o pill.png
  # Nine slices let the rounded selection stretch to any width.
  slice() { magick pill.png -crop "$2" +repage -depth 8 -strip "PNG32:$out/pill_$1.png"; }
  slice nw 12x12+0+0;  slice n 16x12+12+0;  slice ne 12x12+28+0
  slice w 12x16+0+12;  slice c 16x16+12+12; slice e 12x16+28+12
  slice sw 12x12+0+28; slice s 16x12+12+28; slice se 12x12+28+28
  # GRUB will not draw a bar thinner than its font, so the picture is mostly clear.
  bar() { magick -size 8x30 xc:none -fill "$2" -draw 'rectangle 0,12 7,17' -strip "PNG32:$out/$1_c.png"; }
  bar bar '#585b70'; bar fill '#a6e3a1'
  font=$(find ${pkgs.inter} -name 'InterVariable.ttf' | head -1)
  test -n "$font"
  for size in 16 18 20; do
    grub-mkfont --name "Inter" --size $size --range 0x20-0x7e --output $out/inter-$size.pf2 "$font"
  done
'';

# The animated half: Plymouth runs as soon as the kernel does.
splash = pkgs.runCommand "xos-plymouth-theme" {
  nativeBuildInputs = [ pkgs.imagemagick pkgs.librsvg ];
} ''
  theme=$out/share/plymouth/themes/xos
  mkdir -p $theme
  cp ${background}/background.png $theme/
  cp ${./splash.script} $theme/xos.script
  rsvg-convert -w 680 -h 200 ${wordmark} -o word.png
  # Letters start at 0, 6 and 12 of 17 cells; every letter gets a 5-cell box.
  number=1
  for x in 0 240 480; do
    magick word.png -crop 200x200+$x+0 +repage -depth 8 -strip PNG32:$theme/letter-$number.png
    number=$((number + 1))
  done
  magick -size 320x6 xc:'#45475a' PNG32:$theme/track.png
  magick -size 320x6 xc:'#a6e3a1' PNG32:$theme/fill.png
  cat > $theme/xos.plymouth <<EOF
  [Plymouth Theme]
  Name=XOS
  Description=The XOS lettering over the desktop wallpaper
  ModuleName=script

  [script]
  ImageDir=$theme
  ScriptFile=$theme/xos.script
  EOF
'';
}
