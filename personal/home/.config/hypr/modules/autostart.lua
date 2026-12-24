local function _1_()
  hl.exec_cmd("dbus-update-activation-environment --systemd WAYLAND_DISPLAY XDG_CURRENT_DESKTOP XCURSOR_THEME XCURSOR_SIZE")
  hl.exec_cmd("xrdb -merge \"$HOME/.Xresources\"")
  hl.exec_cmd("swww-daemon")
  hl.exec_cmd("$HOME/.config/hypr/scripts/restore-wallpaper.sh")
  hl.exec_cmd("qs")
  return hl.exec_cmd("mkdir -p \"$HOME/Videos/clips\" && gpu-screen-recorder -w screen -r 120 -ro \"$HOME/Videos/clips\" -o \"$HOME/Videos/clips\" -c mp4 -f 60 -a \"$(pactl get-default-sink).monitor|$(pactl get-default-source)\"")
end
hl.on("hyprland.start", _1_)
local apps = require("modules.programs")
local function _2_()
  return hl.exec_cmd(("s=\"${XDG_STATE_HOME:-$HOME/.local/state}/impasto\"; " .. "if test -f \"$s/plugins-pending\"; then r=$(cat \"$s/plugins-pending\"); " .. "elif test -d \"/var/cache/hyprpm/$USER\" && { hyprpm reload; " .. "hyprctl plugin list | grep -q \"^no plugins loaded\" && hyprpm list | grep -q true; }; " .. "then r=$(sed -n 3p \"$s/version\"); else exit 0; fi; " .. "test -x \"$r/setup\" && " .. apps.terminal .. " --hold \"$r/setup\" plugins"))
end
return hl.on("hyprland.start", _2_)
