-- Source after existing global bindings. Do not use with X/C/D in named submaps.
local qs = 'qs -p "${XDG_CONFIG_HOME:-$HOME/.config}/quickshell/shell.qml" ipc call panel '
for _, key in ipairs({"X", "x", "C", "c", "D", "d"}) do
    hl.unbind("SUPER + " .. key)
end
hl.bind("SUPER + X", hl.dsp.exec_cmd(qs .. "launch"), {
    description = "Quickshell · Open applications (direct IPC)"
})
hl.bind("SUPER + C", hl.dsp.exec_cmd(qs .. "toggle session"), {
    description = "Quickshell · Session (direct IPC)"
})
hl.bind("SUPER + D", hl.dsp.exec_cmd(qs .. "desktop"), {
    description = "Quickshell · Desktop focus (direct IPC)"
})
