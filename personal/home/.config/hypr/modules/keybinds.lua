local apps = require("modules.programs")
local function with_virtual_desktops(method, arguments, fallback)
  local function _1_()
    local api = hl.plugin.virtual_desktops
    if api then
      local action = api[method]
      if action then
        return action(table.unpack(arguments))
      else
        return error(("virtual-desktops plugin method is missing: " .. method))
      end
    else
      if fallback then
        local action
        if (type(fallback) == "function") then
          action = fallback()
        else
          action = fallback
        end
        if action then
          return hl.dispatch(action)
        else
          return error("virtual-desktops fallback returned no action")
        end
      else
        return error("virtual-desktops plugin is not loaded")
      end
    end
  end
  return _1_
end
do
  local function _7_()
    return hl.exec_cmd("if ! hyprctl plugin list | grep -Fq 'virtual-desktops'; then\n    hyprctl plugin load '/home/l/.local/lib/hypr/virtual-desktops.so'\nfi\nhyprctl keyword plugin:virtual-desktops:names '1:main, 2:web, 3:code, 4:chat, 5:media'\nhyprctl keyword plugin:virtual-desktops:cycleworkspaces '0'\nhyprctl keyword plugin:virtual-desktops:cycle_populated_only '0'\nhyprctl keyword plugin:virtual-desktops:rememberlayout 'size'\nhyprctl keyword plugin:virtual-desktops:notifyinit '0'\nhyprctl keyword plugin:virtual-desktops:verbose_logging '0'")
  end
  hl.on("hyprland.start", _7_)
  local function _8_()
    return hl.exec_cmd("if ! hyprctl plugin list | grep -Fq 'virtual-desktops'; then\n    hyprctl plugin load '/home/l/.local/lib/hypr/virtual-desktops.so'\nfi\nhyprctl keyword plugin:virtual-desktops:names '1:main, 2:web, 3:code, 4:chat, 5:media'\nhyprctl keyword plugin:virtual-desktops:cycleworkspaces '0'\nhyprctl keyword plugin:virtual-desktops:cycle_populated_only '0'\nhyprctl keyword plugin:virtual-desktops:rememberlayout 'size'\nhyprctl keyword plugin:virtual-desktops:notifyinit '0'\nhyprctl keyword plugin:virtual-desktops:verbose_logging '0'")
  end
  hl.on("config.reloaded", _8_)
  hl.bind("SUPER + CTRL + 1", with_virtual_desktops("vdesk", {"main"}, hl.dsp.focus({on_current_monitor = true, workspace = 1})))
  hl.bind("SUPER + CTRL + 2", with_virtual_desktops("vdesk", {"web"}, hl.dsp.focus({on_current_monitor = true, workspace = 2})))
  hl.bind("SUPER + CTRL + 3", with_virtual_desktops("vdesk", {"code"}, hl.dsp.focus({on_current_monitor = true, workspace = 3})))
  hl.bind("SUPER + CTRL + 4", with_virtual_desktops("vdesk", {"chat"}, hl.dsp.focus({on_current_monitor = true, workspace = 4})))
  hl.bind("SUPER + CTRL + 5", with_virtual_desktops("vdesk", {"media"}, hl.dsp.focus({on_current_monitor = true, workspace = 5})))
  hl.bind("SUPER + TAB", with_virtual_desktops("lastdesk", {}, hl.dsp.focus({on_current_monitor = true, workspace = "previous"})))
  local function _9_()
    return hl.dsp.focus({on_current_monitor = true, workspace = math.max(1, ((hl.get_active_workspace().id or 2) - 1))})
  end
  hl.bind("CTRL + ALT + left", with_virtual_desktops("prevdesk", {}, _9_))
  hl.bind("CTRL + ALT + right", with_virtual_desktops("nextdesk", {}, hl.dsp.focus({on_current_monitor = true, workspace = "+1"})))
  hl.bind("SUPER + SHIFT + TAB", with_virtual_desktops("movetolastdesk", {}, hl.dsp.window.move({workspace = "previous"})))
  hl.bind("SUPER + CTRL + left", with_virtual_desktops("movetoprevdesk", {}, hl.dsp.window.move({workspace = "previous"})))
  hl.bind("SUPER + CTRL + right", with_virtual_desktops("movetonextdesk", {}, hl.dsp.window.move({workspace = "+1"})))
  hl.bind("SUPER + mouse_down", with_virtual_desktops("backcyclevdesks", {}, hl.dsp.focus({on_current_monitor = true, workspace = "previous"})))
  hl.bind("SUPER + mouse_up", with_virtual_desktops("cyclevdesks", {}, hl.dsp.focus({on_current_monitor = true, workspace = "+1"})))
  hl.bind("SUPER + CTRL + R", with_virtual_desktops("vdeskreset", {}))
end
do
  hl.bind("SUPER + return", hl.dsp.exec_cmd(apps.terminal))
  hl.bind("SUPER + Q", hl.dsp.window.close())
  hl.bind("SUPER + E", hl.dsp.exec_cmd("emacsclient --create-frame --no-wait --alternate-editor=''"), {description = "Emacs \194\183 Open or start a client frame"})
  hl.bind("SUPER + slash", hl.dsp.exec_cmd("emacsclient --create-frame --no-wait --alternate-editor='' --eval '(laluxx/global-search)'"), {description = "Emacs \194\183 Search file contents"})
  hl.bind("SUPER + SHIFT + E", hl.dsp.exec_cmd("emacsclient --create-frame --no-wait --alternate-editor='' --eval '(call-interactively (quote consult-recent-file))'"), {description = "Emacs \194\183 Recent files in a new frame"})
  hl.bind("SUPER + ALT + E", hl.dsp.exec_cmd("emacsclient --reuse-frame --no-wait --alternate-editor='' --eval '(call-interactively (quote consult-buffer))'"), {description = "Emacs \194\183 Switch buffer or recent file"})
  hl.bind("SUPER + CTRL + E", hl.dsp.exec_cmd("emacsclient --reuse-frame --no-wait --alternate-editor='' --eval '(laluxx/global-file-search)'"), {description = "Emacs \194\183 Search file names"})
  hl.bind("SUPER + CTRL + SHIFT + E", hl.dsp.exec_cmd("emacsclient --reuse-frame --no-wait --alternate-editor='' --eval '(call-interactively (quote execute-extended-command))'"), {description = "Emacs \194\183 Run a command"})
  hl.bind("SUPER + C", hl.dsp.exec_cmd("hyprpicker --autocopy"))
  hl.bind("SUPER + V", hl.dsp.window.float({action = "toggle"}))
  hl.bind("SUPER + X", hl.dsp.exec_cmd("caelestia shell drawers toggle launcher"))
  hl.bind("SUPER + P", hl.dsp.window.pseudo())
  hl.bind("SUPER + ALT + K", hl.dsp.window.cycle_next({next = true}))
  hl.bind("SUPER + J", hl.dsp.window.cycle_next({next = false}))
  hl.bind("SUPER + W", hl.dsp.exec_cmd("qs ipc call wallpaper favourite"))
  hl.bind("F11", hl.dsp.window.fullscreen_state({action = "toggle", client = 2, internal = 0}))
  hl.bind("SUPER + grave", hl.dsp.exec_cmd("~/.config/hypr/scripts/screenshot.sh"))
  hl.bind("SUPER + A", hl.dsp.exec_cmd("wayscriber -a"))
  hl.bind("SUPER + escape", hl.dsp.exec_cmd("~/.config/hypr/scripts/clip.sh"))
  hl.bind("SUPER + F1", hl.dsp.exec_cmd("~/.config/hypr/scripts/clip.sh -v"))
  hl.bind("SUPER + F2", hl.dsp.exec_cmd("~/.config/hypr/scripts/clip.sh"), {description = "Clips \194\183 Save the last 2 minutes without opening"})
  hl.bind("SUPER + F", hl.dsp.layout("move +col"))
  hl.bind("SUPER + B", hl.dsp.layout("move -col"))
  hl.bind("SUPER + SHIFT + F", hl.dsp.layout("movewindowto r"))
  hl.bind("SUPER + SHIFT + B", hl.dsp.layout("movewindowto l"))
  hl.bind("SUPER + SHIFT + up", hl.dsp.layout("movewindowto u"))
  hl.bind("SUPER + SHIFT + down", hl.dsp.layout("movewindowto d"))
  hl.bind("SUPER + left", hl.dsp.focus({direction = "left"}))
  hl.bind("SUPER + right", hl.dsp.focus({direction = "right"}))
  hl.bind("SUPER + up", hl.dsp.focus({direction = "up"}))
  hl.bind("SUPER + down", hl.dsp.focus({direction = "down"}))
  hl.bind("SUPER + S", hl.dsp.workspace.toggle_special("magic"))
  hl.bind("SUPER + SHIFT + S", hl.dsp.window.move({workspace = "special:magic"}))
  hl.bind("SUPER + mouse:272", hl.dsp.window.drag(), {mouse = true})
  hl.bind("SUPER + mouse:273", hl.dsp.window.resize(), {mouse = true})
  hl.bind("XF86AudioRaiseVolume", hl.dsp.exec_cmd("wpctl set-volume -l 1 @DEFAULT_AUDIO_SINK@ 5%+"), {locked = true, repeating = true, non_consuming = true})
  hl.bind("XF86AudioLowerVolume", hl.dsp.exec_cmd("wpctl set-volume @DEFAULT_AUDIO_SINK@ 5%-"), {locked = true, repeating = true, non_consuming = true})
  hl.bind("XF86AudioMute", hl.dsp.exec_cmd("wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle"), {locked = true, repeating = true})
  hl.bind("XF86AudioMicMute", hl.dsp.exec_cmd("wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle"), {locked = true, repeating = true})
  hl.bind("XF86MonBrightnessUp", hl.dsp.exec_cmd("brightnessctl -e4 -n2 set 5%+"), {locked = true, repeating = true})
  hl.bind("XF86MonBrightnessDown", hl.dsp.exec_cmd("brightnessctl -e4 -n2 set 5%-"), {locked = true, repeating = true})
  hl.bind("XF86AudioNext", hl.dsp.exec_cmd("playerctl next"), {locked = true})
  hl.bind("XF86AudioPause", hl.dsp.exec_cmd("playerctl play-pause"), {locked = true})
  hl.bind("XF86AudioPlay", hl.dsp.exec_cmd("playerctl play-pause"), {locked = true})
  hl.bind("XF86AudioPrev", hl.dsp.exec_cmd("playerctl previous"), {locked = true})
end
do
  local function _10_()
    return hl.dispatch(hl.dsp.focus({on_current_monitor = true, workspace = 1}))
  end
  hl.bind("SUPER + 1", _10_)
  hl.bind("SUPER + SHIFT + 1", hl.dsp.window.move({workspace = 1}))
  local function _11_()
    return hl.dispatch(hl.dsp.focus({on_current_monitor = true, workspace = 2}))
  end
  hl.bind("SUPER + 2", _11_)
  hl.bind("SUPER + SHIFT + 2", hl.dsp.window.move({workspace = 2}))
  local function _12_()
    return hl.dispatch(hl.dsp.focus({on_current_monitor = true, workspace = 3}))
  end
  hl.bind("SUPER + 3", _12_)
  hl.bind("SUPER + SHIFT + 3", hl.dsp.window.move({workspace = 3}))
  local function _13_()
    return hl.dispatch(hl.dsp.focus({on_current_monitor = true, workspace = 4}))
  end
  hl.bind("SUPER + 4", _13_)
  hl.bind("SUPER + SHIFT + 4", hl.dsp.window.move({workspace = 4}))
  local function _14_()
    return hl.dispatch(hl.dsp.focus({on_current_monitor = true, workspace = 5}))
  end
  hl.bind("SUPER + 5", _14_)
  hl.bind("SUPER + SHIFT + 5", hl.dsp.window.move({workspace = 5}))
  local function _15_()
    return hl.dispatch(hl.dsp.focus({on_current_monitor = true, workspace = 6}))
  end
  hl.bind("SUPER + 6", _15_)
  hl.bind("SUPER + SHIFT + 6", hl.dsp.window.move({workspace = 6}))
  local function _16_()
    return hl.dispatch(hl.dsp.focus({on_current_monitor = true, workspace = 7}))
  end
  hl.bind("SUPER + 7", _16_)
  hl.bind("SUPER + SHIFT + 7", hl.dsp.window.move({workspace = 7}))
  local function _17_()
    return hl.dispatch(hl.dsp.focus({on_current_monitor = true, workspace = 8}))
  end
  hl.bind("SUPER + 8", _17_)
  hl.bind("SUPER + SHIFT + 8", hl.dsp.window.move({workspace = 8}))
  local function _18_()
    return hl.dispatch(hl.dsp.focus({on_current_monitor = true, workspace = 9}))
  end
  hl.bind("SUPER + 9", _18_)
  hl.bind("SUPER + SHIFT + 9", hl.dsp.window.move({workspace = 9}))
  local function _19_()
    return hl.dispatch(hl.dsp.focus({on_current_monitor = true, workspace = 10}))
  end
  hl.bind("SUPER + 0", _19_)
  hl.bind("SUPER + SHIFT + 0", hl.dsp.window.move({workspace = 10}))
end
local occupied = {}
local function normalize_key(key)
  return string.gsub(string.upper(key), "%s+", "")
end
local function reserve_key(key)
  occupied[normalize_key(key)] = true
  return nil
end
local profile_keys = {}
local profile_taken = {}
local state = (os.getenv("XDG_STATE_HOME") or (os.getenv("HOME") .. "/.local/state"))
local profile_file = io.open((state .. "/quickshell/keys.tsv"))
if profile_file then
  local contents = profile_file:read("*a")
  profile_file:close()
  for line in string.gmatch(contents, "[^\n]+") do
    for description, combination in string.gmatch(line, "^([^#\t][^\t]*)\t(.*)$") do
      profile_keys[description] = combination
      if (combination ~= "") then
        profile_taken[normalize_key(combination)] = true
      else
      end
    end
  end
else
end
local function bind_if_free(key, action, options)
  local fallback
  if (key == "") then
    fallback = ""
  else
    fallback = key
  end
  local description = options.description
  local chosen = profile_keys[description]
  if (chosen == nil) then
    if ((fallback == "") or profile_taken[normalize_key(fallback)]) then
      chosen = ""
    else
      chosen = fallback
    end
  else
  end
  local normalized = normalize_key(chosen)
  if ((chosen ~= "") and not occupied[normalized]) then
    occupied[normalized] = true
    return hl.bind(chosen, action, options)
  else
    return nil
  end
end
for _, key in ipairs({"SUPER + RETURN", "SUPER + Q", "SUPER + E", "SUPER + C", "SUPER + V", "SUPER + X", "SUPER + P", "SUPER + ALT + K", "SUPER + J", "SUPER + W", "F11", "SUPER + GRAVE", "SUPER + A", "SUPER + ESCAPE", "SUPER + F1", "SUPER + F2", "SUPER + F", "SUPER + B", "SUPER + SHIFT + F", "SUPER + SHIFT + B", "SUPER + SHIFT + UP", "SUPER + SHIFT + DOWN", "SUPER + LEFT", "SUPER + RIGHT", "SUPER + UP", "SUPER + DOWN", "SUPER + S", "SUPER + SHIFT + S", "SUPER + MOUSE:272", "SUPER + MOUSE:273", "XF86AUDIO RAISEVOLUME", "XF86AUDIO LOWERVOLUME", "XF86AUDIO MUTE", "XF86AUDIO MICMUTE", "XF86MONBRIGHTNESSUP", "XF86MONBRIGHTNESSDOWN", "XF86AUDIONEXT", "XF86AUDIOPAUSE", "XF86AUDIOPLAY", "XF86AUDIOPREVIOUS", "SUPER + TAB", "SUPER + SHIFT + TAB", "SUPER + CTRL + LEFT", "SUPER + CTRL + RIGHT", "SUPER + MOUSE_DOWN", "SUPER + MOUSE_UP", "SUPER + CTRL + R", "CTRL + ALT + LEFT", "CTRL + ALT + RIGHT"}) do
  reserve_key(key)
end
for _, key in ipairs({"SUPER + SLASH", "SUPER + SHIFT + E", "SUPER + ALT + E", "SUPER + CTRL + E", "SUPER + CTRL + SHIFT + E"}) do
  reserve_key(key)
end
for i = 1, 10 do
  local digit
  if (i == 10) then
    digit = "0"
  else
    digit = tostring(i)
  end
  reserve_key(("SUPER + " .. digit))
  reserve_key(("SUPER + SHIFT + " .. digit))
  reserve_key(("SUPER + CTRL + " .. digit))
end
bind_if_free("SUPER + ALT + B", hl.dsp.exec_cmd(apps.browser), {description = "Applications \194\183 Open the browser"})
bind_if_free("SUPER + SHIFT + Q", hl.dsp.window.kill(), {description = "Windows \194\183 Kill the focused window"})
local function _27_()
  local window = hl.get_active_window()
  if window then
    local was_floating = window.floating
    hl.dispatch(hl.dsp.window.float({action = "toggle"}))
    if not was_floating then
      local monitor = hl.get_active_monitor()
      if monitor then
        local scale = (monitor.scale or 1)
        hl.dispatch(hl.dsp.window.resize({x = math.floor(((monitor.width / scale) * 0.6)), y = math.floor(((monitor.height / scale) * 0.6)), exact = true}))
        return hl.dispatch(hl.dsp.window.center())
      else
        return nil
      end
    else
      return nil
    end
  else
    return nil
  end
end
bind_if_free("SUPER + SHIFT + SPACE", _27_, {description = "Windows \194\183 Float or tile the window"})
local function _31_()
  local workspace = hl.get_active_workspace()
  local layout_name = (workspace and workspace.tiled_layout)
  if (layout_name == "dwindle") then
    hl.dispatch(hl.dsp.layout("togglesplit"))
  else
  end
  if (layout_name == "master") then
    return hl.dispatch(hl.dsp.layout("orientationnext"))
  else
    return nil
  end
end
bind_if_free("SUPER + SHIFT + J", _31_, {description = "Windows \194\183 Flip the split direction"})
bind_if_free("SUPER + SHIFT + L", hl.dsp.global("quickshell:layout"), {description = "Windows \194\183 Cycle the layout"})
bind_if_free("ALT + TAB", hl.dsp.window.cycle_next(), {repeating = true, description = "Windows \194\183 Next window"})
bind_if_free("ALT + SHIFT + TAB", hl.dsp.window.cycle_next({next = false}), {repeating = true, description = "Windows \194\183 Previous window"})
bind_if_free("SUPER + SHIFT + LEFT", hl.dsp.window.move({direction = "l"}), {description = "Windows \194\183 Move the window left"})
bind_if_free("SUPER + SHIFT + RIGHT", hl.dsp.window.move({direction = "r"}), {description = "Windows \194\183 Move the window right"})
bind_if_free("SUPER + SHIFT + mouse:272", hl.dsp.window.drag(), {mouse = true, description = "Windows \194\183 Drag the window"})
bind_if_free("SUPER + SHIFT + mouse:273", hl.dsp.window.resize(), {mouse = true, description = "Windows \194\183 Resize the window"})
local before = {}
local showing = {}
for _, monitor in ipairs((hl.get_monitors() or {})) do
  local active = monitor.active_workspace
  if active then
    showing[monitor.name] = active.id
  else
  end
end
local function _35_(workspace)
  local monitor = (workspace and workspace.monitor)
  if monitor then
    local name = monitor.name
    if (showing[name] and (showing[name] ~= workspace.id)) then
      before[name] = showing[name]
    else
    end
    showing[name] = workspace.id
    return nil
  else
    return nil
  end
end
hl.on("workspace.active", _35_)
local function screen_order()
  local state0 = (os.getenv("XDG_STATE_HOME") or (os.getenv("HOME") .. "/.local/state"))
  local file = io.open((state0 .. "/quickshell/workspaces"))
  if not file then
    return nil
  else
    local content = file:read("*a")
    file:close()
    local lines = {}
    for line in string.gmatch(content, "[^\n]+") do
      if ((line ~= "") and (string.sub(line, 1, 1) ~= "#")) then
        table.insert(lines, line)
      else
      end
    end
    if (lines[1] ~= "screen") then
      return nil
    else
      local order = {}
      for index, name in ipairs(lines) do
        if (index > 1) then
          table.insert(order, name)
        else
        end
      end
      return order
    end
  end
end
local function screen_base(monitor)
  local order = (monitor and screen_order())
  local base = 0
  for index, name in ipairs((order or {})) do
    if (name == monitor.name) then
      base = ((index - 1) * 10)
    else
    end
  end
  return base
end
local function trade_workspace(direction)
  local function _43_()
    local here = hl.get_active_monitor()
    if here then
      hl.dispatch(hl.dsp.focus({monitor = direction}))
      local there = hl.get_active_monitor()
      if (there and (there.name ~= here.name)) then
        local order = screen_order()
        if not order then
          return hl.dispatch(hl.dsp.workspace.swap_monitors({monitor1 = here.name, monitor2 = there.name}))
        else
          local from = here.active_workspace
          local to = there.active_workspace
          if (from and to) then
            local leaving = (hl.get_workspace_windows(from.id) or {})
            local arriving = (hl.get_workspace_windows(to.id) or {})
            for _, window in ipairs(leaving) do
              hl.dispatch(hl.dsp.window.move({workspace = to.id, window = ("address:" .. window.address), follow = false}))
            end
            for _, window in ipairs(arriving) do
              hl.dispatch(hl.dsp.window.move({workspace = from.id, window = ("address:" .. window.address), follow = false}))
            end
            return nil
          else
            return nil
          end
        end
      else
        return nil
      end
    else
      return nil
    end
  end
  return _43_
end
local function move_to_workspace(index)
  local function _48_()
    local monitor = hl.get_active_monitor()
    return hl.dispatch(hl.dsp.window.move({workspace = (screen_base(monitor) + index)}))
  end
  return _48_
end
for i = 1, 10 do
  local digit
  if (i == 10) then
    digit = "0"
  else
    digit = tostring(i)
  end
  bind_if_free(("SUPER + ALT + " .. digit), move_to_workspace(i), {description = ("Workspaces \194\183 Move the window to workspace " .. i)})
end
local scratchpad = "special:scratchpad"
local function send_to_scratchpad()
  local window = hl.get_active_window()
  if window then
    if (window.workspace and (window.workspace.name == scratchpad)) then
      local monitor = hl.get_active_monitor()
      if (monitor and monitor.active_workspace) then
        return hl.dispatch(hl.dsp.window.move({workspace = monitor.active_workspace.id}))
      else
        return nil
      end
    else
      return hl.dispatch(hl.dsp.window.move({workspace = scratchpad, follow = false}))
    end
  else
    return nil
  end
end
bind_if_free("SUPER + Z", hl.dsp.workspace.toggle_special("scratchpad"), {description = "Workspaces \194\183 Show or hide the scratchpad"})
bind_if_free("SUPER + SHIFT + Z", send_to_scratchpad, {description = "Workspaces \194\183 Send the window to or from the scratchpad"})
bind_if_free("SUPER + ALT + left", hl.dsp.window.move({monitor = "l"}), {description = "Screens \194\183 Send the window to the screen left"})
bind_if_free("SUPER + ALT + right", hl.dsp.window.move({monitor = "r"}), {description = "Screens \194\183 Send the window to the screen right"})
bind_if_free("SUPER + ALT + SHIFT + left", trade_workspace("l"), {description = "Screens \194\183 Take the workspace to the screen left"})
bind_if_free("SUPER + ALT + SHIFT + right", trade_workspace("r"), {description = "Screens \194\183 Take the workspace to the screen right"})
bind_if_free("XF86Launch6", hl.dsp.exec_cmd("wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle"), {locked = true, description = "Media \194\183 Mute microphone (Acer)"})
bind_if_free("Caps_Lock", hl.dsp.global("quickshell:capsLock"), {ignore_mods = true, non_consuming = true, description = "Shell \194\183 Report Caps Lock"})
bind_if_free("CTRL + ALT + Delete", hl.dsp.global("quickshell:session"), {description = "Session \194\183 Session menu"})
bind_if_free("XF86PowerOff", hl.dsp.global("quickshell:session"), {description = "Session \194\183 Session menu from power button"})
bind_if_free("SUPER + L", hl.dsp.global("quickshell:lock"), {description = "Session \194\183 Lock the screen"})
bind_if_free("SUPER + SHIFT + E", hl.dsp.exec_cmd("command -v hyprshutdown >/dev/null 2>&1 && hyprshutdown || hyprctl dispatch 'hl.dsp.exit()'"), {description = "Session \194\183 Exit Hyprland"})
bind_if_free("SUPER + SHIFT + D", hl.dsp.dpms(), {locked = true, description = "Utilities \194\183 Turn the screen off or back on"})
bind_if_free("SUPER + SPACE", hl.dsp.global("quickshell:launcher"), {description = "Shell \194\183 Open the launcher"})
if not occupied.SUPER_L then
  occupied["SUPER_L"] = true
  hl.bind("SUPER_L", hl.dsp.global("quickshell:superTap"), {release = true, ignore_mods = true, description = "Shell \194\183 Open launcher when Super is tapped"})
  hl.bind("SUPER_L", hl.dsp.global("quickshell:workspaceNumber"), {ignore_mods = true, non_consuming = true, description = "Shell \194\183 Show workspace numbers while Super is held"})
else
end
bind_if_free("SUPER + SHIFT + A", hl.dsp.global("quickshell:controls"), {description = "Shell \194\183 Open the control centre"})
bind_if_free("SUPER + ALT + TAB", hl.dsp.global("quickshell:overview"), {description = "Shell \194\183 Open the workspace overview"})
bind_if_free("SUPER + comma", hl.dsp.global("quickshell:settings"), {description = "Shell \194\183 Open settings"})
bind_if_free("SUPER + T", hl.dsp.global("quickshell:appearance"), {description = "Shell \194\183 Open appearance"})
bind_if_free("SUPER + SHIFT + T", hl.dsp.global("quickshell:palette"), {description = "Shell \194\183 Open the palette"})
bind_if_free("SUPER + U", hl.dsp.global("quickshell:stats"), {description = "Shell \194\183 Open system statistics"})
bind_if_free("SUPER + SHIFT + P", hl.dsp.global("quickshell:pet"), {description = "Shell \194\183 Open the pet"})
bind_if_free("SUPER + G", hl.dsp.global("quickshell:games"), {description = "Shell \194\183 Open games"})
bind_if_free("SUPER + ALT + S", hl.dsp.global("quickshell:notes"), {description = "Shell \194\183 Open notes"})
bind_if_free("SUPER + K", hl.dsp.global("quickshell:board"), {description = "Shell \194\183 Open the task board"})
bind_if_free("SUPER + SHIFT + K", hl.dsp.global("quickshell:board"), {description = "Shell \194\183 Open the task board (alternate)"})
bind_if_free("SUPER + H", hl.dsp.global("quickshell:keys"), {description = "Shell \194\183 Show every key"})
bind_if_free("SUPER + SHIFT + H", hl.dsp.global("quickshell:cheatsheetWindow"), {description = "Shell \194\183 Open the cheatsheet in a window"})
bind_if_free("SUPER + CTRL + B", hl.dsp.global("quickshell:zen"), {description = "Shell \194\183 Hide or show the bar"})
bind_if_free("SUPER + CTRL + W", hl.dsp.global("quickshell:widgets"), {description = "Shell \194\183 Hide or show desktop widgets"})
bind_if_free("SUPER + SHIFT + G", hl.dsp.global("quickshell:game"), {description = "Shell \194\183 Turn game mode on or off"})
bind_if_free("SUPER + I", hl.dsp.global("quickshell:packages"), {description = "Shell \194\183 Open packages"})
bind_if_free("SUPER + SHIFT + M", hl.dsp.global("quickshell:machines"), {description = "Shell \194\183 Open virtual machines"})
bind_if_free("SUPER + O", hl.dsp.global("quickshell:servers"), {description = "Shell \194\183 Open development servers"})
bind_if_free("SUPER + Y", hl.dsp.global("quickshell:screentime"), {description = "Shell \194\183 Open screen time"})
bind_if_free("SUPER + SHIFT + W", hl.dsp.global("quickshell:camera"), {description = "Shell \194\183 Open camera effects"})
bind_if_free("SUPER + SHIFT + V", hl.dsp.global("quickshell:clipboard"), {description = "Shell \194\183 Open the clipboard history"})
bind_if_free("SUPER + period", hl.dsp.global("quickshell:emoji"), {description = "Shell \194\183 Pick an emoji"})
bind_if_free("SUPER + SHIFT + C", hl.dsp.global("quickshell:picker"), {description = "Shell \194\183 Pick a colour off the screen"})
bind_if_free("Print", hl.dsp.global("quickshell:capture"), {description = "Shell \194\183 Open capture surface from Print"})
bind_if_free("SUPER + SHIFT + R", hl.dsp.global("quickshell:record"), {description = "Shell \194\183 Start or stop recording the screen"})
bind_if_free("", hl.dsp.global("quickshell:osk"), {description = "Shell \194\183 Show or hide the on-screen keyboard"})
bind_if_free("", hl.dsp.global("quickshell:capture"), {description = "Shell \194\183 Open the capture surface"})
bind_if_free("", hl.dsp.global("quickshell:captureRegion"), {description = "Shell \194\183 Capture a region"})
bind_if_free("", hl.dsp.global("quickshell:captureWindow"), {description = "Shell \194\183 Capture a window"})
bind_if_free("", hl.dsp.global("quickshell:captureScreen"), {description = "Shell \194\183 Capture the whole screen"})
bind_if_free("", hl.dsp.global("quickshell:captureEdit"), {description = "Shell \194\183 Capture a region and annotate it"})
bind_if_free("", hl.dsp.global("quickshell:captureText"), {description = "Shell \194\183 Read a region as text"})
bind_if_free("", hl.dsp.global("quickshell:widgetsEdit"), {description = "Shell \194\183 Arrange the desktop widgets"})
bind_if_free("", hl.dsp.global("quickshell:media"), {description = "Shell \194\183 Open the media panel"})
bind_if_free("", hl.dsp.global("quickshell:connectivity"), {description = "Shell \194\183 Open Wi-Fi, Bluetooth and Sound"})
bind_if_free("", hl.dsp.global("quickshell:dismissNotification"), {description = "Shell \194\183 Dismiss the notification"})
local function start_line(command)
  local escaped = string.gsub(command, "'", "'\\''")
  return ("sh -c 'if command -v uwsm-app >/dev/null; then exec uwsm-app -- sh -c \"$1\"; " .. "else exec sh -c \"$1\"; fi' _ '" .. escaped .. "'")
end
local function toggle_scratchpad(name, command)
  local target = ("special:" .. name)
  local workspace = hl.get_workspace(target)
  if ((command ~= "") and (not workspace or (workspace.windows == 0))) then
    hl.dispatch(hl.dsp.exec_cmd(start_line(command), {workspace = target}))
  else
  end
  return hl.dispatch(hl.dsp.workspace.toggle_special(name))
end
local scratchpad_file = io.open((state .. "/quickshell/scratchpads.tsv"))
if scratchpad_file then
  local contents = scratchpad_file:read("*a")
  scratchpad_file:close()
  for line in string.gmatch(contents, "[^\n]+") do
    for name, combination, label, command in string.gmatch(line, "^([^#\t][^\t]*)\t([^\t]*)\t([^\t]*)\t?(.*)$") do
      local normalized = normalize_key(combination)
      if ((combination ~= "") and not occupied[normalized]) then
        occupied[normalized] = true
        local function _55_()
          return toggle_scratchpad(name, command)
        end
        local _56_
        if (label == "") then
          _56_ = name
        else
          _56_ = label
        end
        hl.bind(combination, _55_, {description = ("Workspaces \194\183 Scratchpad " .. _56_)})
      else
      end
    end
  end
else
end
hl.bind("switch:on:Lid Switch", hl.dsp.global("quickshell:lidClosed"), {locked = true, description = "Session \194\183 Laptop lid closed"})
return hl.bind("switch:off:Lid Switch", hl.dsp.global("quickshell:lidOpened"), {locked = true, description = "Session \194\183 Laptop lid opened"})
