-- Optional persistent bindings. Load this AFTER your normal bindings in your
-- Hyprland Lua configuration. Do not load it if these chords are also needed
-- inside named submaps; integrate the two commands into those maps manually.
-- The exact config path avoids dispatching into the nested Caelestia shell.
local qs = 'qs -p "${XDG_CONFIG_HOME:-$HOME/.config}/quickshell/shell.qml" ipc call panel '

hl.unbind("SUPER + X")
hl.unbind("SUPER + x")
hl.unbind("SUPER + C")
hl.unbind("SUPER + c")

hl.bind("SUPER + X", hl.dsp.exec_cmd(qs .. "apps"), {
    description = "Shell · Open the launcher"
})
hl.bind("SUPER + C", hl.dsp.exec_cmd(qs .. "toggle session"), {
    description = "Session · Session menu"
})
