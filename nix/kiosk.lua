-- The installer's compositor: one full-screen window, shown on every screen.
-- A laptop may be watched through a USB-C display on another graphics chip.
hl.monitor({ output = "", mode = "preferred", position = "auto", scale = 1 })
hl.config({
    general = { gaps_in = 0, gaps_out = 0, border_size = 0 },
    decoration = { rounding = 0, blur = { enabled = false }, shadow = { enabled = false } },
    animations = { enabled = false },
    input = { kb_layout = "us", follow_mouse = 1 },
    misc = { disable_hyprland_logo = true, disable_splash_rendering = true, force_default_wallpaper = 0,
             background_color = "rgb(11111b)" },
    ecosystem = { no_update_news = true, no_donation_nag = true },
})
hl.window_rule({ name = "installer", match = { class = ".*" }, fullscreen = true })

local copies = {}
local function show_everywhere()
    local first
    for _, screen in ipairs(hl.get_monitors()) do
        if not copies[screen.name] then first = first or screen end
    end
    if not first then
        -- The original was unplugged: a copy takes over.
        for name in pairs(copies) do
            hl.monitor({ output = name, mode = "preferred", position = "auto", scale = 1, mirror = "" })
        end
        copies = {}
        return
    end
    for _, screen in ipairs(hl.get_monitors()) do
        if screen.name ~= first.name and not copies[screen.name] then
            copies[screen.name] = true
            hl.monitor({ output = screen.name, mode = "preferred", position = "auto", scale = 1, mirror = first.name })
        end
    end
end
hl.on("monitor.added", show_everywhere)
hl.on("monitor.removed", show_everywhere)
hl.on("hyprland.start", function()
    show_everywhere()
    hl.exec_cmd("@installer@")
    hl.exec_cmd("@report@")
end)
