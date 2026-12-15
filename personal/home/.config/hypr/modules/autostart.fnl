;; ╭──────────────────────────────────────────────────────────────────────────╮
;; │                                                                          │
;; │   A U T O S T A R T                                                      │
;; │   processes launched with the session                                    │
;; │                                                                          │
;; │   github.com/andreumassanet/impasto                                      │
;; │                                                                          │
;; ╰──────────────────────────────────────────────────────────────────────────╯

;; Preserve the existing Caelestia, swww, replay recorder, and awww startup.
;; Do not start Impasto's default shell (`qs -d`) beside the user's shell.
(import-macros {:autostart autostart} :lisp/hyprlisp)
(autostart
 "dbus-update-activation-environment --systemd WAYLAND_DISPLAY XDG_CURRENT_DESKTOP"
 "swww-daemon"
 "$HOME/.config/hypr/scripts/restore-wallpaper.sh"
 "qs -c caelestia"
 "mkdir -p \"$HOME/Videos/clips\" && gpu-screen-recorder -w screen -r 120 -ro \"$HOME/Videos/clips\" -o \"$HOME/Videos/clips\" -c mp4 -f 60 -a \"$(pactl get-default-sink).monitor|$(pactl get-default-source)\"")

;; The installer can finish plugin setup after login without changing the
;; user's terminal preference.
(local apps (require :modules.programs))
(hl.on
 "hyprland.start"
 (fn []
   (hl.exec_cmd
    (.. "s=\"${XDG_STATE_HOME:-$HOME/.local/state}/impasto\"; "
        "if test -f \"$s/plugins-pending\"; then r=$(cat \"$s/plugins-pending\"); "
        "elif test -d \"/var/cache/hyprpm/$USER\" && { hyprpm reload; "
        "hyprctl plugin list | grep -q \"^no plugins loaded\" && hyprpm list | grep -q true; }; "
        "then r=$(sed -n 3p \"$s/version\"); else exit 0; fi; "
        "test -x \"$r/setup\" && " apps.terminal " --hold \"$r/setup\" plugins"))))
